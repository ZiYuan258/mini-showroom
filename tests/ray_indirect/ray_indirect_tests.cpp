#include "raytrace/Ray.h"
#include "raytrace/Intersect.h"
#include "raytrace/RayScene.h"
#include "raytrace/RayLighting.h"
#include "raytrace/RayIndirect.h"

#include "core/framebuffer/Framebuffer.h"
#include "core/image/Texture.h"
#include "geometry/Mesh.h"
#include "scene/Scene.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <limits>
#include <string>
#include <utility>

namespace
{
    int g_failures = 0;
    constexpr float kEpsilon = 1.0e-4F;
    constexpr float kPi = 3.14159265358979323846F;

    void check(bool ok, const char *name)
    {
        std::printf("  [%s] %s\n", ok ? "PASS" : "FAIL", name);
        if (!ok)
        {
            ++g_failures;
        }
    }

    bool near(float a, float b, float eps = kEpsilon)
    {
        return std::fabs(a - b) <= eps;
    }

    bool nearVec3(const Vec3 &a, const Vec3 &b, float eps = kEpsilon)
    {
        return near(a.x, b.x, eps) && near(a.y, b.y, eps) && near(a.z, b.z, eps);
    }

    Vec3 clamp01(const Vec3 &value)
    {
        return {std::clamp(value.x, 0.0F, 1.0F), std::clamp(value.y, 0.0F, 1.0F),
                std::clamp(value.z, 0.0F, 1.0F)};
    }

    Material makeMaterial(const Vec3 &diffuse, const Vec3 &specular, float shininess = 32.0F)
    {
        Material material;
        material.diffuse = diffuse;
        material.specular = specular;
        material.shininess = shininess;
        material.opacity = 1.0F;
        return material;
    }

    Mesh planeMesh(const Material &material, float z, float x0, float x1, float y0, float y1)
    {
        Mesh mesh;
        mesh.materials.push_back(material);
        const Vertex a = [] (const Vec3 &position) { Vertex v; v.position = position; return v; }({x0, y0, z});
        const Vertex b = [] (const Vec3 &position) { Vertex v; v.position = position; return v; }({x1, y0, z});
        const Vertex c = [] (const Vec3 &position) { Vertex v; v.position = position; return v; }({x1, y1, z});
        const Vertex d = [] (const Vec3 &position) { Vertex v; v.position = position; return v; }({x0, y1, z});
        Face first;
        first.vertices = {a, b, c};
        first.materialIndex = 0;
        Face second;
        second.vertices = {a, c, d};
        second.materialIndex = 0;
        mesh.faces = {first, second};
        return mesh;
    }

    Material texturedPanelMaterial()
    {
        Material material = makeMaterial({1.0F, 1.0F, 1.0F}, {0.0F, 0.0F, 0.0F});
        material.hasDiffuseMap = true;
        material.diffuseMapPath =
            std::string(SHOWROOM_ASSET_DIR) +
            "/models/carving_elephant_textures/carved_wooden_elephant_diff_2k.jpg";
        return material;
    }

    Mesh texturedPanelMesh(const Material &material)
    {
        Mesh mesh;
        mesh.materials.push_back(material);
        const Vec3 positions[4] = {{-2.0F, -2.5F, 4.0F}, {2.0F, -2.5F, 4.0F},
                                   {2.0F, 2.5F, 4.0F}, {-2.0F, 2.5F, 4.0F}};
        const float uvs[4][2] = {{0.0F, 0.0F}, {1.0F, 0.0F}, {1.0F, 1.0F}, {0.0F, 1.0F}};
        Vertex vertices[4];
        for (int i = 0; i < 4; ++i)
        {
            vertices[i].position = positions[i];
            vertices[i].hasTexCoord = true;
            vertices[i].texCoord = {uvs[i][0], uvs[i][1]};
        }
        Face first;
        first.vertices = {vertices[0], vertices[1], vertices[2]};
        first.materialIndex = 0;
        Face second;
        second.vertices = {vertices[0], vertices[2], vertices[3]};
        second.materialIndex = 0;
        mesh.faces = {first, second};
        return mesh;
    }

    std::size_t addPlane(Scene &scene, const char *name, const Material &material, float z,
                         float x0, float x1, float y0, float y1)
    {
        const std::size_t meshIndex = scene.addMesh(planeMesh(material, z, x0, x1, y0, y1));
        scene.addInstance({name, meshIndex, Mat4::identity(), true});
        return meshIndex;
    }

    Scene baseScene()
    {
        Scene scene;
        scene.camera.eye = {0.0F, 0.0F, 3.0F};
        scene.camera.target = {0.0F, 0.0F, 0.0F};
        scene.camera.up = {0.0F, 1.0F, 0.0F};
        scene.camera.fovYRadians = kPi * 0.5F;
        scene.camera.aspect = 1.0F;
        scene.ambient = {0.0F, 0.0F, 0.0F};
        scene.background = {0.0F, 0.0F, 0.0F};
        return scene;
    }

    bool centerHit(const Scene &scene, const RayScene &geometry, Ray &ray, RayHit &hit)
    {
        return makeCameraRay(scene.camera, 0, 0, 1, 1, ray) &&
               geometry.intersect(ray, 0.0F, 1.0e9F, hit);
    }

    Scene panelBounceScene(const Vec3 &mirrorSpecular, const Vec3 &panelDiffuse,
                           const Vec3 &ambient, const Vec3 &background)
    {
        Scene scene = baseScene();
        scene.ambient = ambient;
        scene.background = background;
        addPlane(scene, "mirror", makeMaterial({0.0F, 0.0F, 0.0F}, mirrorSpecular), 0.0F,
                 -10.0F, 10.0F, -10.0F, 10.0F);
        addPlane(scene, "panel", makeMaterial(panelDiffuse, {0.0F, 0.0F, 0.0F}), 4.0F,
                 -2.0F, 2.0F, -2.0F, 2.0F);
        return scene;
    }
} // namespace

int runRayIndirectTests()
{
    g_failures = 0;

    std::printf("Reflect direction helper\n");
    {
        const float s = 1.0F / std::sqrt(2.0F);
        Vec3 out{9.0F, 9.0F, 9.0F};
        check(reflectDirection({0.0F, 0.0F, -1.0F}, {0.0F, 0.0F, 1.0F}, out) &&
                  nearVec3(out, {0.0F, 0.0F, 1.0F}),
              "normal incidence reflects straight back");
        check(reflectDirection({s, 0.0F, -s}, {0.0F, 0.0F, 1.0F}, out) &&
                  nearVec3(out, {s, 0.0F, s}),
              "45-degree incidence reflects to the mirrored side");
        check(reflectDirection({s, 0.0F, -s}, {0.0F, 0.0F, 2.0F}, out) &&
                  nearVec3(out, {s, 0.0F, s}),
              "non-unit normal is normalized before reflecting");
        check(reflectDirection({1.0F, 0.0F, 0.0F}, {0.0F, 0.0F, 1.0F}, out) &&
                  nearVec3(out, {1.0F, 0.0F, 0.0F}),
              "grazing incidence preserves tangent direction");
        out = {7.0F, 8.0F, 9.0F};
        check(!reflectDirection({0.0F, 0.0F, 0.0F}, {0.0F, 0.0F, 1.0F}, out) &&
                  nearVec3(out, {0.0F, 0.0F, 0.0F}),
              "zero incident direction fails and clears output");
        out = {7.0F, 8.0F, 9.0F};
        check(!reflectDirection({0.0F, 0.0F, -1.0F}, {0.0F, 0.0F, 0.0F}, out) &&
                  nearVec3(out, {0.0F, 0.0F, 0.0F}),
              "zero normal fails and clears output");
        check(!reflectDirection({std::numeric_limits<float>::quiet_NaN(), 0.0F, -1.0F},
                                {0.0F, 0.0F, 1.0F}, out),
              "non-finite incident direction fails");
    }

    std::printf("Mirror ray, background miss and toggle\n");
    {
        Scene scene = baseScene();
        scene.background = {0.2F, 0.4F, 0.6F};
        addPlane(scene, "mirror", makeMaterial({0.0F, 0.0F, 0.0F}, {0.5F, 0.25F, 0.125F}),
                 0.0F, -10.0F, 10.0F, -10.0F, 10.0F);
        RayScene geometry;
        geometry.buildOpaque(scene);
        RayTextures textures;
        Ray ray;
        RayHit hit;
        const bool hitOk = centerHit(scene, geometry, ray, hit);

        RayIndirectStats stats;
        const Vec3 color = shadeRayIndirect(scene, geometry, textures, ray, hit, true, true, &stats);
        check(hitOk && stats.primaryRays == 1 && stats.primaryHits == 1 && stats.misses == 0,
              "primary center ray is counted as one hit");
        check(stats.reflectionRays == 1 && stats.reflectionHits == 0 &&
                  stats.reflectionMisses == 1,
              "isolated mirror launches one reflected ray that misses the scene");
        check(stats.shadowRays == 0 && stats.shadowBlocked == 0,
              "scene without lights launches no shadow rays");
        check(nearVec3(color, {0.1F, 0.1F, 0.075F}),
              "missed reflection uses the background tinted by specular weight");
        check(nearVec3(shadeRayDirect(scene, geometry, textures, ray, hit), {0.0F, 0.0F, 0.0F}),
              "direct-only baseline for the same mirror is black");

        RayIndirectStats disabled;
        disabled.reflectionRays = 99;
        const Vec3 directColor =
            shadeRayIndirect(scene, geometry, textures, ray, hit, true, false, &disabled);
        check(nearVec3(directColor, shadeRayDirect(scene, geometry, textures, ray, hit)) &&
                  disabled.reflectionRays == 0 && disabled.reflectionHits == 0 &&
                  disabled.reflectionMisses == 0 && disabled.shadowRays == 0,
              "disabled toggle matches shadeRayDirect and clears reflection counters");
    }

    std::printf("Per-material mirror weights\n");
    {
        Scene scene = panelBounceScene({0.25F, 0.5F, 0.75F}, {1.0F, 1.0F, 1.0F},
                                       {1.0F, 1.0F, 1.0F}, {0.0F, 0.0F, 0.0F});
        RayScene geometry;
        geometry.buildOpaque(scene);
        RayTextures textures;
        Ray ray;
        RayHit hit;
        centerHit(scene, geometry, ray, hit);
        RayIndirectStats stats;
        const Vec3 color = shadeRayIndirect(scene, geometry, textures, ray, hit, true, true, &stats);
        check(nearVec3(color, {0.25F, 0.5F, 0.75F}),
              "colored specular produces a per-channel tinted reflection");
        check(stats.reflectionRays == 1 && stats.reflectionHits == 1 &&
                  stats.reflectionMisses == 0,
              "panel behind the camera is reached by the reflection only");

        Scene oversize = panelBounceScene({2.0F, 0.5F, -1.0F}, {1.0F, 1.0F, 1.0F},
                                          {1.0F, 1.0F, 1.0F}, {0.0F, 0.0F, 0.0F});
        RayScene oversizeGeometry;
        oversizeGeometry.buildOpaque(oversize);
        centerHit(oversize, oversizeGeometry, ray, hit);
        check(nearVec3(shadeRayIndirect(oversize, oversizeGeometry, textures, ray, hit),
                       {1.0F, 0.5F, 0.0F}),
              "mirror weights clamp above one and reject negative channels");

        Scene nonFinite = panelBounceScene(
            {std::numeric_limits<float>::quiet_NaN(), 0.5F, 0.25F}, {1.0F, 1.0F, 1.0F},
            {1.0F, 1.0F, 1.0F}, {0.0F, 0.0F, 0.0F});
        RayScene nonFiniteGeometry;
        nonFiniteGeometry.buildOpaque(nonFinite);
        centerHit(nonFinite, nonFiniteGeometry, ray, hit);
        check(nearVec3(shadeRayIndirect(nonFinite, nonFiniteGeometry, textures, ray, hit),
                       {0.0F, 0.5F, 0.25F}),
              "non-finite mirror weight becomes zero without poisoning color");

        Scene matte = panelBounceScene({0.0F, 0.0F, 0.0F}, {1.0F, 1.0F, 1.0F},
                                       {1.0F, 1.0F, 1.0F}, {0.0F, 0.0F, 0.0F});
        RayScene matteGeometry;
        matteGeometry.buildOpaque(matte);
        centerHit(matte, matteGeometry, ray, hit);
        RayIndirectStats matteStats;
        const Vec3 matteColor =
            shadeRayIndirect(matte, matteGeometry, textures, ray, hit, true, true, &matteStats);
        check(nearVec3(matteColor, {0.0F, 0.0F, 0.0F}) && matteStats.reflectionRays == 0 &&
                  matteStats.reflectionHits == 0,
              "zero specular skips the reflection ray entirely");
    }

    std::printf("One bounce radiance and one-bounce limit\n");
    {
        Scene scene = baseScene();
        scene.ambient = {0.5F, 0.5F, 0.5F};
        addPlane(scene, "mirror", makeMaterial({0.0F, 0.0F, 0.0F}, {0.5F, 0.25F, 0.1F}),
                 0.0F, -10.0F, 10.0F, -10.0F, 10.0F);
        Material panel = makeMaterial({0.8F, 0.6F, 0.4F}, {1.0F, 1.0F, 1.0F});
        addPlane(scene, "panel", panel, 4.0F, -2.0F, 2.0F, -2.0F, 2.0F);
        RayScene geometry;
        geometry.buildOpaque(scene);
        RayTextures textures;
        Ray ray;
        RayHit hit;
        centerHit(scene, geometry, ray, hit);
        RayIndirectStats stats;
        const Vec3 color = shadeRayIndirect(scene, geometry, textures, ray, hit, true, true, &stats);
        check(nearVec3(color, {0.2F, 0.075F, 0.02F}),
              "ambient-lit bounce is attenuated by the primary mirror specular");
        check(stats.reflectionRays == 1 && stats.reflectionHits == 1 &&
                  stats.reflectionMisses == 0,
              "primary hit launches exactly one reflected ray");
        check(stats.shadowRays == 0 && stats.shadowBlocked == 0,
              "ambient-only bounce emits no shadow rays");
    }

    std::printf("Reflected hit uses M23 material and texture sampling\n");
    {
        Scene scene = baseScene();
        scene.ambient = {1.0F, 1.0F, 1.0F};
        addPlane(scene, "mirror", makeMaterial({0.0F, 0.0F, 0.0F}, {1.0F, 1.0F, 1.0F}), 0.0F,
                 -10.0F, 10.0F, -10.0F, 10.0F);
        const std::size_t panelMeshIndex =
            scene.addMesh(texturedPanelMesh(texturedPanelMaterial()));
        scene.addInstance({"textured panel", panelMeshIndex, Mat4::identity(), true});
        RayScene geometry;
        geometry.buildOpaque(scene);
        RayTextures textures;
        std::string error;
        const bool loaded = textures.load(scene, &error);
        check(loaded && textures.textureCount() == 1 && textures.find(panelMeshIndex, 0) != nullptr,
              "one reflected-hit texture is cached for the panel material slot");
        Ray ray;
        RayHit hit;
        centerHit(scene, geometry, ray, hit);

        Ray reflectionRay;
        RayHit bounceHit;
        bool bounceOk = false;
        RaySurface bounceSurface;
        Vec3 expectedBounce{};
        // Construct the reflected ray independently from the public helpers.
        RaySurface primarySurface;
        if (sampleRaySurface(scene, ray, hit, textures, primarySurface) &&
            reflectDirection(ray.direction, primarySurface.normal, expectedBounce) &&
            makeRayDirection({0.0F, 0.0F, 1.0e-4F}, expectedBounce, reflectionRay) &&
            geometry.intersect(reflectionRay, 0.0F, std::numeric_limits<float>::infinity(),
                               bounceHit) &&
            sampleRaySurface(scene, reflectionRay, bounceHit, textures, bounceSurface))
        {
            bounceOk = true;
        }
        RayIndirectStats stats;
        const Vec3 actual =
            shadeRayIndirect(scene, geometry, textures, ray, hit, false, true, &stats);
        const Vec3 expected = bounceOk
                                  ? clamp01(shadeRayDirect(scene, geometry, textures,
                                                           reflectionRay, bounceHit, false))
                                  : Vec3{};
        check(bounceOk && nearVec3(actual, expected),
              "indirect color matches M23 shading of the actual reflected hit");
        check(bounceOk && nearVec3(actual, bounceSurface.diffuse),
              "white ambient exposes the texture-interpolated bounce diffuse");
        check(bounceOk && !nearVec3(bounceSurface.diffuse, {1.0F, 1.0F, 1.0F}, 1.0e-3F),
              "the reflected surface is not just the untextured white fallback");
        check(stats.reflectionRays == 1 && stats.reflectionHits == 1 && stats.shadowRays == 0,
              "textured bounce still reports exactly one reflection hit");
    }

    std::printf("Shadow Rays on Primary and Reflected Hits\n");
    {
        Scene scene = baseScene();
        scene.ambient = {0.1F, 0.1F, 0.1F};
        addPlane(scene, "mirror", makeMaterial({0.0F, 0.0F, 0.0F}, {0.5F, 0.5F, 0.5F}),
                 0.0F, -10.0F, 10.0F, -10.0F, 10.0F);
        addPlane(scene, "panel", makeMaterial({0.8F, 0.8F, 0.8F}, {0.0F, 0.0F, 0.0F}),
                 4.0F, -2.0F, 2.0F, -2.0F, 2.0F);
        addPlane(scene, "blocker", makeMaterial({0.2F, 0.2F, 0.2F}, {0.0F, 0.0F, 0.0F}),
                 3.0F, 0.8F, 1.2F, -0.2F, 0.2F);
        Light light;
        light.position = {2.0F, 0.0F, 2.0F};
        light.color = {1.0F, 1.0F, 1.0F};
        light.intensity = 1.0F;
        light.castsShadow = true;
        scene.lights.push_back(light);
        RayScene geometry;
        geometry.buildOpaque(scene);
        RayTextures textures;
        Ray ray;
        RayHit hit;
        centerHit(scene, geometry, ray, hit);

        RayIndirectStats withoutShadow;
        const Vec3 unshadowed =
            shadeRayIndirect(scene, geometry, textures, ray, hit, false, true, &withoutShadow);
        check(withoutShadow.reflectionHits == 1 && withoutShadow.shadowRays == 0 &&
                  withoutShadow.shadowBlocked == 0,
              "shadows disabled suppresses both primary and bounce shadow rays");
        RayIndirectStats withShadow;
        const Vec3 shadowed =
            shadeRayIndirect(scene, geometry, textures, ray, hit, true, true, &withShadow);
        check(withShadow.reflectionRays == 1 && withShadow.reflectionHits == 1,
              "shadow test still follows the one reflected ray to the panel");
        check(withShadow.shadowRays == 2 && withShadow.shadowBlocked == 1,
              "stats aggregate one clear primary shadow ray and one blocked bounce ray");
        check(shadowed.x < unshadowed.x - 0.05F,
              "occluding the reflected light path removes bounce radiance");
    }

    std::printf("Offline renderer, stats and failure paths\n");
    {
        Scene scene = baseScene();
        scene.background = {0.2F, 0.4F, 0.6F};
        addPlane(scene, "mirror", makeMaterial({0.0F, 0.0F, 0.0F}, {0.5F, 0.25F, 0.125F}),
                 0.0F, -10.0F, 10.0F, -10.0F, 10.0F);
        RayScene geometry;
        geometry.buildOpaque(scene);
        RayTextures textures;
        Framebuffer frame(2, 2);
        RayIndirectStats stats;
        check(renderRayIndirect(scene, geometry, textures, frame, true, true, &stats),
              "2x2 offline indirect render succeeds");
        check(stats.primaryRays == 4 && stats.primaryHits == 4 && stats.misses == 0 &&
                  stats.reflectionRays == 4 && stats.reflectionHits == 0 &&
                  stats.reflectionMisses == 4 && stats.shadowRays == 0,
              "renderer counts four primary hits and four escaped reflection rays");
        bool pixelsOk = true;
        for (int y = 0; y < 2; ++y)
        {
            for (int x = 0; x < 2; ++x)
            {
                const Color32 pixel = frame.pixel(x, y);
                pixelsOk = pixelsOk && pixel.r == 89 && pixel.g == 89 && pixel.b == 77 &&
                           pixel.a == 255;
            }
        }
        check(pixelsOk, "four pixels contain sRGB-encoded weight-tinted background reflection");

        Framebuffer directFrame(2, 2);
        renderRayDirect(scene, geometry, textures, directFrame, true);
        Framebuffer offFrame(2, 2);
        RayIndirectStats offStats;
        offStats.reflectionRays = 99;
        check(renderRayIndirect(scene, geometry, textures, offFrame, true, false, &offStats) &&
                  offStats.reflectionRays == 0 && offStats.reflectionHits == 0 &&
                  offStats.reflectionMisses == 0,
              "reflection-off render clears reflection stats");
        bool sameAsDirect = true;
        for (int y = 0; y < 2; ++y)
        {
            for (int x = 0; x < 2; ++x)
            {
                const Color32 a = offFrame.pixel(x, y);
                const Color32 b = directFrame.pixel(x, y);
                sameAsDirect = sameAsDirect && a.r == b.r && a.g == b.g && a.b == b.b &&
                               a.a == b.a;
            }
        }
        check(sameAsDirect, "reflection-off framebuffer equals M23 renderRayDirect pixel for pixel");

        Framebuffer none;
        RayIndirectStats invalid;
        invalid.primaryRays = 7;
        invalid.primaryHits = 7;
        invalid.misses = 7;
        invalid.reflectionRays = 7;
        invalid.reflectionHits = 7;
        invalid.reflectionMisses = 7;
        invalid.shadowRays = 7;
        invalid.shadowBlocked = 7;
        const bool rejected = !renderRayIndirect(scene, geometry, textures, none, true, true,
                                                 &invalid);
        check(rejected && invalid.primaryRays == 0 && invalid.primaryHits == 0 &&
                  invalid.misses == 0 && invalid.reflectionRays == 0 &&
                  invalid.reflectionHits == 0 && invalid.reflectionMisses == 0 &&
                  invalid.shadowRays == 0 && invalid.shadowBlocked == 0,
              "empty framebuffer is rejected and every statistic is cleared");

        Scene invalidCamera = scene;
        invalidCamera.camera.fovYRadians = 0.0F;
        Framebuffer missFrame(2, 2);
        RayIndirectStats missStats;
        check(renderRayIndirect(invalidCamera, geometry, textures, missFrame, true, true,
                                &missStats) &&
                  missStats.primaryRays == 4 && missStats.primaryHits == 0 &&
                  missStats.misses == 4 && missStats.reflectionRays == 0,
              "invalid camera rays count as primary misses and cast no reflection");

        Ray ray;
        RayHit hit;
        centerHit(scene, geometry, ray, hit);
        RayHit missing;
        RayIndirectStats missingStats;
        const Vec3 backgroundColor = shadeRayIndirect(scene, geometry, textures, ray, missing,
                                                      true, true, &missingStats);
        check(nearVec3(backgroundColor, scene.background) && missingStats.primaryRays == 1 &&
                  missingStats.primaryHits == 0 && missingStats.misses == 1 &&
                  missingStats.reflectionRays == 0 && missingStats.shadowRays == 0,
              "invalid hit metadata returns clamped background and counts one miss");
    }

    return g_failures;
}
