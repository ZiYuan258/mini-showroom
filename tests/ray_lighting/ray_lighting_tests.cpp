#include "raytrace/Ray.h"
#include "raytrace/Intersect.h"
#include "raytrace/RayScene.h"
#include "raytrace/RayLighting.h"

#include "core/image/Image.h"
#include "core/image/Texture.h"
#include "geometry/Mesh.h"
#include "scene/Scene.h"

#include <cmath>
#include <cstdint>
#include <cstdio>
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

    Vertex vertex(const Vec3 &position)
    {
        Vertex v;
        v.position = position;
        return v;
    }

    Face face(const Vertex &a, const Vertex &b, const Vertex &c, int materialIndex)
    {
        Face f;
        f.vertices = {a, b, c};
        f.materialIndex = materialIndex;
        return f;
    }

    Mesh receiverMesh(const Material &material)
    {
        Mesh mesh;
        mesh.materials.push_back(material);
        mesh.faces.push_back(face(vertex({-1.5F, -1.5F, 0.0F}), vertex({1.5F, -1.5F, 0.0F}),
                                  vertex({0.0F, 1.5F, 0.0F}), 0));
        return mesh;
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

    std::size_t addObject(Scene &scene, Mesh mesh)
    {
        const std::size_t meshIndex = scene.addMesh(std::move(mesh));
        MeshInstance instance;
        instance.name = "test";
        instance.meshIndex = meshIndex;
        return scene.addInstance(instance);
    }

    Material litMaterial()
    {
        Material material;
        material.diffuse = {0.8F, 0.8F, 0.8F};
        material.specular = {0.0F, 0.0F, 0.0F};
        material.shininess = 32.0F;
        return material;
    }

    Light keyLight()
    {
        Light light;
        light.position = {0.0F, 0.0F, 2.0F};
        light.color = {1.0F, 1.0F, 1.0F};
        light.intensity = 1.0F;
        light.castsShadow = true;
        return light;
    }

    bool centerHit(const Scene &scene, const RayScene &geometry, Ray &ray, RayHit &hit)
    {
        return makeCameraRay(scene.camera, 0, 0, 1, 1, ray) &&
               geometry.intersect(ray, 0.0F, 1.0e9F, hit);
    }

    const std::string kElephantTexture =
        std::string(SHOWROOM_ASSET_DIR) +
        "/models/carving_elephant_textures/carved_wooden_elephant_diff_2k.jpg";
    const std::string kLampGlassTexture =
        std::string(SHOWROOM_ASSET_DIR) +
        "/models/lamp_oil_textures/vintage_oil_lamp_glass_diff_2k_rgba.png";
}

int runRayLightingTests()
{
    g_failures = 0;

    std::printf("Opaque ray-scene filtering and surface attributes\n");
    {
        Scene scene = baseScene();
        Mesh mesh = receiverMesh(litMaterial());
        Material glass;
        glass.opacity = 0.5F;
        mesh.materials.push_back(glass);
        mesh.faces.push_back(face(vertex({-0.2F, -0.2F, 1.0F}), vertex({0.2F, -0.2F, 1.0F}),
                                  vertex({0.0F, 0.2F, 1.0F}), 1));
        addObject(scene, std::move(mesh));

        RayScene full;
        RayScene opaque;
        check(full.build(scene) && full.triangleCount() == 2,
              "build still includes opaque and translucent faces");
        check(opaque.buildOpaque(scene) && opaque.triangleCount() == 1,
              "buildOpaque drops opacity below one");

        Ray ray;
        RayHit hit;
        check(centerHit(scene, opaque, ray, hit),
              "opaque scene still hits the receiver through the center ray");
        RaySurface surface;
        RayTextures textures;
        check(sampleRaySurface(scene, ray, hit, textures, surface) && surface.valid,
              "a valid opaque hit produces a ray surface");
        check(near(surface.normal.x, 0.0F) && near(surface.normal.y, 0.0F) &&
                  near(surface.normal.z, 1.0F),
              "without vertex normals the geometric normal is used");
        check(nearVec3(surface.viewDirection, {0.0F, 0.0F, 1.0F}),
              "view direction points from the hit back to the ray origin");
        check(near(surface.diffuse.x, 0.8F) && near(surface.diffuse.y, 0.8F) &&
                  near(surface.diffuse.z, 0.8F),
              "untextured surface keeps the material diffuse color");
        check(near(hit.u, 0.25F) && near(hit.v, 0.5F),
              "center hit has the expected triangle barycentrics");

        RayScene onlyGlass;
        Scene glassOnly = baseScene();
        Material translucent = litMaterial();
        translucent.opacity = 0.25F;
        addObject(glassOnly, receiverMesh(translucent));
        check(!onlyGlass.buildOpaque(glassOnly) && onlyGlass.empty(),
              "a scene containing only translucent faces has no opaque geometry");
    }

    std::printf("Vertex normals, UVs, textures and invalid attributes\n");
    {
        Scene scene = baseScene();
        Mesh mesh;
        Material material = litMaterial();
        material.diffuse = {0.5F, 0.5F, 0.5F};
        material.hasDiffuseMap = true;
        material.diffuseMapPath = kElephantTexture;
        mesh.materials.push_back(material);
        Vertex a = vertex({-1.0F, -1.0F, 0.0F});
        Vertex b = vertex({1.0F, -1.0F, 0.0F});
        Vertex c = vertex({0.0F, 1.0F, 0.0F});
        a.hasNormal = b.hasNormal = c.hasNormal = true;
        a.normal = {0.0F, 0.0F, 1.0F};
        b.normal = {1.0F, 0.0F, 0.0F};
        c.normal = {0.0F, 1.0F, 0.0F};
        a.hasTexCoord = b.hasTexCoord = c.hasTexCoord = true;
        a.texCoord = {0.0F, 0.0F};
        b.texCoord = {1.0F, 0.0F};
        c.texCoord = {0.0F, 1.0F};
        mesh.faces.push_back(face(a, b, c, 0));
        addObject(scene, std::move(mesh));

        RayScene geometry;
        check(geometry.buildOpaque(scene), "textured triangle scene builds");
        Ray ray;
        RayHit hit;
        check(centerHit(scene, geometry, ray, hit), "center ray hits textured triangle");

        RayTextures textures;
        std::string error;
        check(textures.load(scene, &error) && textures.textureCount() == 1 &&
                  textures.find(0, 0) != nullptr && error.empty(),
              "RayTextures loads an existing diffuse map into its slot");
        check(textures.find(1, 0) == nullptr && textures.find(0, 2) == nullptr,
              "out-of-range texture slots return nullptr");

        RaySurface surface;
        check(sampleRaySurface(scene, ray, hit, textures, surface),
              "textured surface attributes can be sampled");
        const Vec3 expectedNormal = normalize(Vec3{0.25F, 0.5F, 0.25F});
        check(nearVec3(surface.normal, expectedNormal, 2.0e-4F),
              "vertex normals are transformed, barycentrically interpolated and normalized");
        check(near(surface.u, 0.25F) && near(surface.v, 0.5F),
              "UV coordinates are barycentrically interpolated");

        Image image = Image::load(kElephantTexture);
        Texture reference(std::move(image));
        const Texel texel = reference.sampleBilinear(surface.u, surface.v, 0.0F);
        const Vec3 expectedDiffuse{0.5F * texel.r, 0.5F * texel.g, 0.5F * texel.b};
        check(nearVec3(surface.diffuse, expectedDiffuse, 2.0e-4F),
              "diffuse color is multiplied by the bilinearly sampled texel");

        RayTextures emptyTextures;
        check(sampleRaySurface(scene, ray, hit, emptyTextures, surface) &&
                  near(surface.diffuse.x, 0.5F),
              "a missing loaded texture falls back to the material diffuse color");

        scene.meshes[0].faces[0].vertices[0].hasTexCoord = false;
        check(sampleRaySurface(scene, ray, hit, textures, surface) &&
                  near(surface.diffuse.x, 0.5F),
              "incomplete vertex UVs disable texture sampling");

        RayHit bad = hit;
        bad.triangleIndex = 99;
        check(!sampleRaySurface(scene, ray, bad, textures, surface) && !surface.valid,
              "invalid triangle index fails and clears the surface");
        bad = hit;
        bad.instanceIndex = -1;
        check(!sampleRaySurface(scene, ray, bad, textures, surface) && !surface.valid,
              "invalid instance index fails");

        Scene materialless = baseScene();
        Mesh noMaterial;
        noMaterial.faces.push_back(face(vertex({-1, -1, 0}), vertex({1, -1, 0}),
                                        vertex({0, 1, 0}), -1));
        addObject(materialless, std::move(noMaterial));
        RayScene noMaterialGeometry;
        Ray materiallessRay;
        RayHit materiallessHit;
        check(noMaterialGeometry.buildOpaque(materialless) &&
                  centerHit(materialless, noMaterialGeometry, materiallessRay, materiallessHit) &&
                  sampleRaySurface(materialless, materiallessRay, materiallessHit, emptyTextures,
                                   surface) &&
                  near(surface.diffuse.x, 1.0F) && near(surface.specular.x, 0.0F),
              "a face without a valid material uses neutral fallback material");
    }

    std::printf("Back faces and material texture loader\n");
    {
        Scene scene = baseScene();
        addObject(scene, receiverMesh(litMaterial()));
        RayScene geometry;
        geometry.buildOpaque(scene);
        scene.camera.eye = {0.0F, 0.0F, -3.0F};
        Ray ray;
        RayHit hit;
        RayTextures textures;
        RaySurface surface;
        check(centerHit(scene, geometry, ray, hit) && !hit.frontFace &&
                  sampleRaySurface(scene, ray, hit, textures, surface) &&
                  nearVec3(surface.normal, {0.0F, 0.0F, -1.0F}),
              "shading normal is flipped toward the incoming side of a back face");

        RayTextures loaded;
        Scene textured = baseScene();
        Mesh mesh;
        Material good = litMaterial();
        good.hasDiffuseMap = true;
        good.diffuseMapPath = kElephantTexture;
        Material transparent = litMaterial();
        transparent.opacity = 0.5F;
        transparent.hasDiffuseMap = true;
        transparent.diffuseMapPath = kLampGlassTexture;
        mesh.materials = {good, transparent, litMaterial()};
        mesh.faces.push_back(face(vertex({-1, -1, 0}), vertex({1, -1, 0}),
                                  vertex({0, 1, 0}), 0));
        addObject(textured, std::move(mesh));
        std::string error;
        check(loaded.load(textured, &error) && loaded.textureCount() == 2 &&
                  loaded.translucentSkipped == 0 && loaded.translucentMaterials == 1 &&
                  error.empty(),
              "loader loads the RGBA map of a translucent material and counts it");
        check(loaded.find(0, 0) != nullptr && loaded.find(0, 1) != nullptr &&
                  loaded.find(0, 2) == nullptr,
              "opaque mapped, translucent mapped and unmapped slots are distinguished");

        loaded.clear();
        check(loaded.textureCount() == 0 && loaded.translucentSkipped == 0 &&
                  loaded.translucentMaterials == 0 &&
                  loaded.find(0, 0) == nullptr,
              "clear releases all texture slots and counters");

        Scene broken = baseScene();
        Mesh badMesh;
        Material bad = litMaterial();
        bad.hasDiffuseMap = true;
        bad.diffuseMapPath = "definitely-missing-texture.png";
        badMesh.materials = {bad};
        badMesh.faces.push_back(face(vertex({-1, -1, 0}), vertex({1, -1, 0}),
                                     vertex({0, 1, 0}), 0));
        addObject(broken, std::move(badMesh));
        RayTextures failed;
        error.clear();
        check(!failed.load(broken, &error) && error.find("cannot load texture") != std::string::npos &&
                  failed.textureCount() == 0,
              "missing diffuse map returns false, reports the path and stays empty");

        Scene empty = baseScene();
        RayTextures none;
        check(none.load(empty) && none.textureCount() == 0 && none.translucentSkipped == 0 &&
                  none.translucentMaterials == 0,
              "an empty scene loads without textures");
    }

    std::printf("Direct lighting formula and self-shadow bias\n");
    {
        Scene scene = baseScene();
        Material material = litMaterial();
        material.diffuse = {0.5F, 0.5F, 0.5F};
        addObject(scene, receiverMesh(material));
        scene.ambient = {0.2F, 0.2F, 0.2F};
        scene.lights.push_back(keyLight());
        RayScene geometry;
        geometry.buildOpaque(scene);
        RayTextures textures;
        RayRenderStats stats;
        Framebuffer framebuffer(1, 1);
        check(renderRayDirect(scene, geometry, textures, framebuffer, true, &stats),
              "one-pixel direct render succeeds");
        const Color32 pixel = framebuffer.pixel(0, 0);
        check(pixel.r == 153 && pixel.g == 153 && pixel.b == 153 && pixel.a == 255,
              "(0.2*0.5 + 0.5*1.0) rounds to 153 in all color channels");
        check(stats.primaryRays == 1 && stats.primaryHits == 1 && stats.misses == 0,
              "renderer reports one primary ray and one hit");
        check(stats.shadowRays == 1 && stats.shadowBlocked == 0,
              "shadow ray does not self-intersect its own surface");

        Ray ray;
        RayHit hit;
        centerHit(scene, geometry, ray, hit);
        RayShadowStats lightStats;
        const Vec3 shaded =
            shadeRayDirect(scene, geometry, textures, ray, hit, true, &lightStats);
        check(nearVec3(shaded, {0.6F, 0.6F, 0.6F}) && lightStats.shadowRays == 1 &&
                  lightStats.shadowBlocked == 0,
              "shadeRayDirect agrees with the analytic unshadowed value");
    }

    std::printf("Multi-light accumulation, specular and clamping\n");
    {
        Scene scene = baseScene();
        Material material = litMaterial();
        material.diffuse = {0.4F, 0.4F, 0.4F};
        addObject(scene, receiverMesh(material));
        Light white = keyLight();
        white.intensity = 0.5F;
        Light green = keyLight();
        green.position = {0.0F, 0.0F, 4.0F};
        green.color = {0.0F, 1.0F, 0.0F};
        green.intensity = 0.25F;
        scene.lights = {white, green};
        RayScene geometry;
        geometry.buildOpaque(scene);
        RayTextures textures;
        Ray ray;
        RayHit hit;
        centerHit(scene, geometry, ray, hit);
        RayShadowStats stats;
        const Vec3 shaded = shadeRayDirect(scene, geometry, textures, ray, hit, true, &stats);
        check(nearVec3(shaded, {0.2F, 0.3F, 0.2F}),
              "two lights accumulate channel-wise and colored light only adds its channels");
        check(stats.shadowRays == 2 && stats.shadowBlocked == 0,
              "both shadow-casting lights receive a visibility ray");

        scene.lights.clear();
        Light spec = keyLight();
        spec.color = {1.0F, 0.8F, 0.5F};
        spec.intensity = 0.6F;
        scene.lights.push_back(spec);
        scene.meshes[0].materials[0].diffuse = {0.0F, 0.0F, 0.0F};
        scene.meshes[0].materials[0].specular = {1.0F, 1.0F, 1.0F};
        scene.meshes[0].materials[0].shininess = 8.0F;
        const Vec3 glossy = shadeRayDirect(scene, geometry, textures, ray, hit, false);
        check(nearVec3(glossy, {0.6F, 0.48F, 0.3F}),
              "exactly aligned N, L and V produce full Blinn-Phong specular");

        scene.meshes[0].materials[0].specular = {0.0F, 0.0F, 0.0F};
        scene.meshes[0].materials[0].diffuse = {1.0F, 1.0F, 1.0F};
        scene.lights.clear();
        for (int i = 0; i < 3; ++i)
        {
            Light bright = keyLight();
            bright.position = {0.0F, 0.0F, 2.0F + static_cast<float>(i)};
            scene.lights.push_back(bright);
        }
        const Vec3 clamped = shadeRayDirect(scene, geometry, textures, ray, hit, false);
        check(nearVec3(clamped, {1.0F, 1.0F, 1.0F}),
              "direct lighting clamps accumulated radiance to one per channel");

        scene.lights.clear();
        Light dark = keyLight();
        dark.intensity = 0.0F;
        scene.lights.push_back(dark);
        RayShadowStats zeroStats;
        const Vec3 darkResult =
            shadeRayDirect(scene, geometry, textures, ray, hit, true, &zeroStats);
        check(nearVec3(darkResult, {0.0F, 0.0F, 0.0F}) && zeroStats.shadowRays == 0,
              "zero-intensity light contributes nothing and casts no shadow ray");

        scene.lights.clear();
        Light behind = keyLight();
        behind.position = {0.0F, 0.0F, -2.0F};
        scene.lights.push_back(behind);
        scene.ambient = {0.1F, 0.1F, 0.1F};
        RayShadowStats backStats;
        const Vec3 backResult =
            shadeRayDirect(scene, geometry, textures, ray, hit, true, &backStats);
        check(nearVec3(backResult, {0.1F, 0.1F, 0.1F}) && backStats.shadowRays == 0,
              "light behind the surface adds nothing and casts no shadow ray");
    }

    std::printf("Hard shadows, light flags and global shadow switch\n");
    {
        Scene scene = baseScene();
        Material surfaceMaterial = litMaterial();
        Material blockerMaterial = litMaterial();
        Mesh mesh;
        mesh.materials = {surfaceMaterial, blockerMaterial};
        mesh.faces.push_back(face(vertex({-1.5F, -1.5F, 0.0F}), vertex({1.5F, -1.5F, 0.0F}),
                                  vertex({0.0F, 1.5F, 0.0F}), 0));
        mesh.faces.push_back(face(vertex({0.3F, -0.3F, 0.5F}), vertex({0.7F, -0.3F, 0.5F}),
                                  vertex({0.5F, 0.3F, 0.5F}), 1));
        addObject(scene, std::move(mesh));
        scene.ambient = {0.1F, 0.1F, 0.1F};
        Light light = keyLight();
        light.position = {1.0F, 0.0F, 1.0F};
        scene.lights.push_back(light);

        RayScene geometry;
        check(geometry.buildOpaque(scene) && geometry.triangleCount() == 2,
              "receiver and opaque blocker both enter the ray scene");
        RayTextures textures;
        Ray ray;
        RayHit hit;
        check(centerHit(scene, geometry, ray, hit), "primary ray hits the receiver, not blocker");
        RayShadowStats litStats;
        const Vec3 unshadowed =
            shadeRayDirect(scene, geometry, textures, ray, hit, false, &litStats);
        check(litStats.shadowRays == 0 &&
                  nearVec3(unshadowed, {0.08F + 0.8F * std::sqrt(0.5F), 0.08F + 0.8F * std::sqrt(0.5F),
                                        0.08F + 0.8F * std::sqrt(0.5F)}),
              "shadowsEnabled=false keeps direct light and casts no rays");

        RayShadowStats blockedStats;
        const Vec3 blocked =
            shadeRayDirect(scene, geometry, textures, ray, hit, true, &blockedStats);
        check(nearVec3(blocked, {0.08F, 0.08F, 0.08F}) && blockedStats.shadowRays == 1 &&
                  blockedStats.shadowBlocked == 1,
              "blocker between receiver and light removes only that light's direct term");

        scene.lights[0].castsShadow = false;
        RayShadowStats flagStats;
        const Vec3 unflagged =
            shadeRayDirect(scene, geometry, textures, ray, hit, true, &flagStats);
        check(nearVec3(unflagged, unshadowed) && flagStats.shadowRays == 0 &&
                  flagStats.shadowBlocked == 0,
              "a light with castsShadow=false never tests the blocker");

        scene.meshes[0].materials[1].opacity = 0.5F;
        scene.lights[0].castsShadow = true;
        RayScene full;
        RayScene opaque;
        check(full.build(scene) && full.triangleCount() == 2,
              "general build keeps a translucent blocker");
        check(opaque.buildOpaque(scene) && opaque.triangleCount() == 1,
              "buildOpaque removes the translucent blocker");
        RayShadowStats translucentIgnored;
        const Vec3 throughGlass =
            shadeRayDirect(scene, opaque, textures, ray, hit, true, &translucentIgnored);
        check(nearVec3(throughGlass, unshadowed) && translucentIgnored.shadowRays == 1 &&
                  translucentIgnored.shadowBlocked == 0,
              "buildOpaque omits translucent faces, so they neither appear nor block in that pass");

        RayShadowStats translucentShadow;
        const Vec3 throughFull =
            shadeRayDirect(scene, full, textures, ray, hit, true, &translucentShadow);
        const float attenuated = 0.08F + 0.8F * std::sqrt(0.5F) * 0.5F;
        check(nearVec3(throughFull, {attenuated, attenuated, attenuated}) &&
                  translucentShadow.shadowRays == 1 && translucentShadow.shadowBlocked == 1,
              "full-geometry shadow ray attenuates direct light by the blocker's (1-alpha)");
    }

    std::printf("Translucent texture alpha and direct-path compositing\n");
    {
        Scene scene = baseScene();
        scene.ambient = {0.2F, 0.2F, 0.2F};
        Mesh stack;
        Material opaque = litMaterial();
        opaque.diffuse = {0.8F, 0.8F, 0.8F};
        Material translucent = litMaterial();
        translucent.diffuse = {0.5F, 0.5F, 0.5F};
        translucent.opacity = 0.5F;
        stack.materials = {opaque, translucent};
        stack.faces.push_back(face(vertex({-2.0F, -2.0F, 0.0F}), vertex({2.0F, -2.0F, 0.0F}),
                                   vertex({0.0F, 2.0F, 0.0F}), 0));
        stack.faces.push_back(face(vertex({-2.0F, -2.0F, 1.0F}), vertex({2.0F, -2.0F, 1.0F}),
                                   vertex({0.0F, 2.0F, 1.0F}), 1));
        addObject(scene, std::move(stack));

        RayScene geometry;
        RayTextures textures;
        Framebuffer frame(1, 1);
        RayRenderStats stats;
        check(geometry.build(scene) && geometry.triangleCount() == 2 &&
                  textures.load(scene) && renderRayDirect(scene, geometry, textures, frame, true,
                                                          &stats),
              "full-scene direct render accepts a translucent surface in front of an opaque one");
        const Color32 pixel = frame.pixel(0, 0);
        check(pixel.r == 33 && pixel.g == 33 && pixel.b == 33 &&
                  stats.primaryRays == 1 && stats.primaryHits == 1 && stats.misses == 0,
              "0.5 x 0.10 translucent + 0.5 x 0.16 opaque composites to 0.13 (33/255)");

        Scene textured = baseScene();
        textured.ambient = {0.0F, 0.0F, 0.0F};
        Mesh glassMesh;
        Material glass = litMaterial();
        glass.opacity = 0.5F;
        glass.hasDiffuseMap = true;
        glass.diffuseMapPath = kLampGlassTexture;
        glassMesh.materials = {glass};
        Vertex a = vertex({-1.0F, -1.0F, 1.0F});
        Vertex b = vertex({1.0F, -1.0F, 1.0F});
        Vertex c = vertex({0.0F, 1.0F, 1.0F});
        a.hasTexCoord = b.hasTexCoord = c.hasTexCoord = true;
        a.texCoord = {0.0F, 0.0F};
        b.texCoord = {1.0F, 0.0F};
        c.texCoord = {0.0F, 1.0F};
        glassMesh.faces.push_back(face(a, b, c, 0));
        addObject(textured, std::move(glassMesh));
        RayScene texturedGeometry;
        RayTextures glassTextures;
        texturedGeometry.build(textured);
        glassTextures.load(textured);
        Ray glassRay;
        RayHit glassHit;
        RaySurface glassSurface;
        const bool glassHitOk = centerHit(textured, texturedGeometry, glassRay, glassHit) &&
                                sampleRaySurface(textured, glassRay, glassHit, glassTextures,
                                                 glassSurface);
        const Texture *loadedGlass = glassTextures.find(0, 0);
        float expectedAlpha = 0.0F;
        if (loadedGlass != nullptr)
        {
            const Texel texel = loadedGlass->sampleBilinear(glassSurface.u, glassSurface.v, 0.0F);
            expectedAlpha = 0.5F * texel.a;
        }
        check(glassHitOk && loadedGlass != nullptr && glassSurface.alpha > 0.0F &&
                  glassSurface.alpha < 0.5F && near(glassSurface.alpha, expectedAlpha, 1.0e-4F),
              "surface alpha multiplies material opacity by the RGBA texture alpha");
    }

    std::printf("Shadow-ray range and full-frame background statistics\n");
    {
        Scene scene = baseScene();
        Mesh mesh;
        mesh.materials = {litMaterial(), litMaterial()};
        mesh.faces.push_back(face(vertex({-1.5F, -1.5F, 0.0F}), vertex({1.5F, -1.5F, 0.0F}),
                                  vertex({0.0F, 1.5F, 0.0F}), 0));
        mesh.faces.push_back(face(vertex({1.3F, -0.3F, 1.5F}), vertex({1.7F, -0.3F, 1.5F}),
                                  vertex({1.5F, 0.3F, 1.5F}), 1));
        addObject(scene, std::move(mesh));
        scene.ambient = {0.1F, 0.1F, 0.1F};
        Light light = keyLight();
        light.position = {1.0F, 0.0F, 1.0F};
        scene.lights.push_back(light);
        RayScene geometry;
        geometry.buildOpaque(scene);
        RayTextures textures;
        Ray ray;
        RayHit hit;
        centerHit(scene, geometry, ray, hit);
        RayShadowStats stats;
        const Vec3 color = shadeRayDirect(scene, geometry, textures, ray, hit, true, &stats);
        check(stats.shadowRays == 1 && stats.shadowBlocked == 0 &&
                  color.x > 0.1F,
              "an occluder farther than the light does not block the shadow ray");

        Scene empty = baseScene();
        empty.background = {0.5F, 0.25F, 1.0F};
        RayScene none;
        RayTextures noTextures;
        Framebuffer frame(2, 2);
        RayRenderStats missStats;
        check(renderRayDirect(empty, none, noTextures, frame, true, &missStats),
              "rendering an empty scene into a 2x2 frame succeeds");
        bool allBackground = true;
        for (int y = 0; y < 2; ++y)
        {
            for (int x = 0; x < 2; ++x)
            {
                const Color32 pixel = frame.pixel(x, y);
                allBackground = allBackground && pixel.r == 128 && pixel.g == 64 &&
                                pixel.b == 255 && pixel.a == 255;
            }
        }
        check(allBackground, "all miss pixels use the rounded scene background color");
        check(missStats.primaryRays == 4 && missStats.primaryHits == 0 &&
                  missStats.misses == 4 && missStats.shadowRays == 0,
              "renderer counts all four primary misses");

        Framebuffer noFrame;
        RayRenderStats invalidStats;
        invalidStats.primaryRays = 99;
        check(!renderRayDirect(empty, none, noTextures, noFrame, true, &invalidStats) &&
                  invalidStats.primaryRays == 0,
              "empty framebuffer is rejected and clears render statistics");

        Scene bad = baseScene();
        addObject(bad, receiverMesh(litMaterial()));
        RayScene badGeometry;
        badGeometry.buildOpaque(bad);
        Ray invalidRay;
        RayHit invalidHit;
        centerHit(bad, badGeometry, invalidRay, invalidHit);
        RayHit missing;
        check(nearVec3(shadeRayDirect(bad, badGeometry, textures, invalidRay, missing),
                       bad.background),
              "invalid hit metadata falls back to the background color");
    }

    return g_failures;
}
