#include "raytrace/Intersect.h"
#include "raytrace/Ray.h"
#include "raytrace/RayScene.h"

#include "geometry/Mesh.h"
#include "scene/Scene.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <limits>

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

    bool emptyHit(const RayHit &hit)
    {
        return !hit.hit && hit.t == 0.0F && hit.instanceIndex == -1 &&
               hit.triangleIndex == -1 && hit.materialIndex == -1;
    }

    Vertex makeVertex(const Vec3 &position)
    {
        Vertex vertex;
        vertex.position = position;
        return vertex;
    }

    void addTriangle(Mesh &mesh, const Vec3 &a, const Vec3 &b, const Vec3 &c, int materialIndex)
    {
        Face face;
        face.vertices = {makeVertex(a), makeVertex(b), makeVertex(c)};
        face.materialIndex = materialIndex;
        mesh.faces.push_back(face);
    }

    Mesh unitTriangle(int materialIndex)
    {
        Mesh mesh;
        addTriangle(mesh, {0, 0, 0}, {1, 0, 0}, {0, 1, 0}, materialIndex);
        return mesh;
    }
}

int runRayTests()
{
    g_failures = 0;

    std::printf("Ray construction, camera rays and surface bias\n");
    {
        Ray ray;
        check(makeRay({0, 0, 0}, {3, 4, 0}, ray) && nearVec3(ray.direction, {0.6F, 0.8F, 0.0F}),
              "makeRay normalizes direction to a unit vector");
        check(nearVec3(rayPoint(ray, 5.0F), {3, 4, 0}), "t is world distance along a unit ray");
        check(makeRayDirection({1, 1, 1}, {-2, 0, 0}, ray) &&
                  nearVec3(ray.direction, {-1, 0, 0}),
              "makeRayDirection accepts an arbitrary non-zero direction");

        ray = {{9, 9, 9}, {1, 0, 0}};
        check(!makeRay({0, 0, 0}, {0, 0, 0}, ray) && nearVec3(ray.origin, {0, 0, 0}) &&
                  nearVec3(ray.direction, {0, 0, 0}),
              "zero-length makeRay fails and clears the ray");
        ray = {{9, 9, 9}, {1, 0, 0}};
        check(!makeRayDirection({4, 5, 6}, {0, 0, 0}, ray) &&
                  nearVec3(ray.origin, {0, 0, 0}),
              "zero direction fails and clears the ray");
        check(!makeRay({std::numeric_limits<float>::quiet_NaN(), 0, 0}, {1, 0, 0}, ray) &&
                  near(ray.origin.x, 0.0F) && nearVec3(ray.direction, {0, 0, 0}),
              "non-finite origin is rejected");

        check(isValidRay({{0, 0, 0}, {0, 0, -1}}), "unit axis ray is valid");
        check(!isValidRay({{0, 0, 0}, {0, 0, 2}}) &&
                  !isValidRay({{0, 0, 0}, {0, 0, 0.5F}}),
              "unnormalized directions are rejected");
        check(!isValidRay({{std::numeric_limits<float>::infinity(), 0, 0}, {0, 0, 1}}),
              "non-finite origin makes a ray invalid");

        Camera camera;
        camera.eye = {0, 0, 3};
        camera.target = {0, 0, 0};
        camera.up = {0, 1, 0};
        camera.fovYRadians = kPi * 0.5F;
        camera.aspect = 2.0F;

        check(makeCameraRay(camera, 0, 0, 4, 2, ray) && nearVec3(ray.origin, camera.eye) &&
                  nearVec3(ray.direction, normalize(Vec3{-1.5F, 0.5F, -1.0F}), 2.0e-4F),
              "top-left ray uses pixel centers, aspect and vertical FOV");
        check(makeCameraRay(camera, 3, 0, 4, 2, ray) &&
                  nearVec3(ray.direction, normalize(Vec3{1.5F, 0.5F, -1.0F}), 2.0e-4F),
              "top-right ray mirrors the horizontal offset");
        check(makeCameraRay(camera, 0, 1, 4, 2, ray) &&
                  nearVec3(ray.direction, normalize(Vec3{-1.5F, -0.5F, -1.0F}), 2.0e-4F),
              "bottom-left ray has image-space y pointing downward");
        camera.aspect = 1.0F;
        check(makeCameraRay(camera, 0, 0, 4, 2, ray) &&
                  nearVec3(ray.direction, normalize(Vec3{-0.75F, 0.5F, -1.0F}), 2.0e-4F),
              "the shared Camera::aspect scales horizontal FOV");
        camera.aspect = 2.0F;
        check(makeCameraRay(camera, 0, 0, 1, 1, ray) &&
                  nearVec3(ray.direction, {0, 0, -1}),
              "a 1x1 viewport casts through the exact view center");
        check(near(length(ray.direction), 1.0F, 1.0e-5F),
              "camera rays always come out unit length");

        check(!makeCameraRay(camera, -1, 0, 4, 2, ray) &&
                  nearVec3(ray.direction, {0, 0, 0}),
              "negative pixel coordinates are rejected");
        check(!makeCameraRay(camera, 4, 0, 4, 2, ray), "pixelX == width is out of range");
        check(!makeCameraRay(camera, 0, 2, 4, 2, ray), "pixelY == height is out of range");
        check(!makeCameraRay(camera, 0, 0, 0, 2, ray), "zero viewport width is rejected");
        Camera badCamera = camera;
        badCamera.fovYRadians = 0.0F;
        check(!makeCameraRay(badCamera, 0, 0, 4, 2, ray), "zero FOV is rejected");
        badCamera.fovYRadians = kPi;
        check(!makeCameraRay(badCamera, 0, 0, 4, 2, ray), "FOV of pi radians is rejected");
        badCamera = camera;
        badCamera.aspect = 0.0F;
        check(!makeCameraRay(badCamera, 0, 0, 4, 2, ray), "non-positive aspect is rejected");
        badCamera = camera;
        badCamera.target = badCamera.eye;
        check(!makeCameraRay(badCamera, 0, 0, 4, 2, ray), "eye == target has no view direction");
        badCamera = camera;
        badCamera.up = {0, 0, 1};
        check(!makeCameraRay(badCamera, 0, 0, 4, 2, ray), "up parallel to view direction is rejected");
        badCamera = camera;
        badCamera.fovYRadians = std::numeric_limits<float>::quiet_NaN();
        check(!makeCameraRay(badCamera, 0, 0, 4, 2, ray), "non-finite FOV is rejected");

        check(nearVec3(offsetRayOrigin({1, 2, 1}, {0, 2, 0}, {0, -1, 0}, 0.01F),
                       {1, 2.01F, 1}),
              "offsetRayOrigin lifts toward the incident side for a front-facing hit");
        check(nearVec3(offsetRayOrigin({1, 2, 1}, {0, 2, 0}, {0, 1, 0}, 0.01F),
                       {1, 1.99F, 1}),
              "offsetRayOrigin flips to the other side for a back-facing incident ray");
        check(nearVec3(offsetRayOrigin({1, 2, 1}, {0, 1, 0}, {0, -1, 0}, 0.0F), {1, 2, 1}),
              "zero bias leaves the point unchanged");
        check(nearVec3(offsetRayOrigin({1, 2, 1}, {0, 1, 0}, {0, -1, 0}, -0.01F), {1, 2, 1}),
              "negative bias is ignored");
        check(nearVec3(offsetRayOrigin({1, 2, 1}, {0, 1, 0}, {0, 0, 0}, 0.01F), {1, 2, 1}),
              "zero incident direction is rejected as degenerate");
        check(nearVec3(offsetRayOrigin({1, 2, 1}, {0, 0, 0}, {0, -1, 0}, 0.01F), {1, 2, 1}),
              "zero geometric normal leaves the point unchanged");
        const Vec3 infinitePoint{std::numeric_limits<float>::infinity(), 0, 0};
        const Vec3 unchanged =
            offsetRayOrigin(infinitePoint, {0, 1, 0}, {0, -1, 0}, 0.01F);
        check(unchanged.x == infinitePoint.x && unchanged.y == 0.0F && unchanged.z == 0.0F,
              "non-finite points are returned unchanged");
    }

    std::printf("Plane intersection\n");
    {
        const Plane plane{{0, 0, 0}, {0, 3, 0}};
        Ray ray = {{0, 2, 0}, {0, -1, 0}};
        RayHit hit;
        check(intersectPlane(ray, plane, 0.0F, 100.0F, hit) && hit.hit &&
                  near(hit.t, 2.0F) && nearVec3(hit.point, {0, 0, 0}) &&
                  nearVec3(hit.geometricNormal, {0, 1, 0}) && hit.frontFace,
              "plane hit normalizes the normal, records frontFace and point");
        ray = {{0, -1, 0}, {0, 1, 0}};
        check(intersectPlane(ray, plane, 0.0F, 100.0F, hit) && near(hit.t, 1.0F) &&
                  hit.frontFace == false && nearVec3(hit.geometricNormal, {0, 1, 0}),
              "back-facing plane hit keeps the original normal and clears frontFace");
        ray = {{0, 2, 0}, {1, 0, 0}};
        hit.hit = true;
        hit.instanceIndex = 9;
        check(!intersectPlane(ray, plane, 0.0F, 100.0F, hit) && emptyHit(hit),
              "ray parallel to the plane misses and clears the hit");
        ray = {{0, 2, 0}, {0, -1, 0}};
        check(intersectPlane(ray, plane, 2.0F, 2.0F, hit) && near(hit.t, 2.0F),
              "t bounds are inclusive on both ends");
        check(!intersectPlane(ray, plane, 0.0F, 1.999F, hit) && emptyHit(hit),
              "hit beyond tMax is rejected");
        check(!intersectPlane(ray, plane, 2.001F, 3.0F, hit),
              "hit before tMin is rejected");
        check(!intersectPlane(ray, plane, 5.0F, 1.0F, hit), "reversed t range is rejected");
        check(intersectPlane(ray, plane, 0.0F, std::numeric_limits<float>::infinity(), hit),
              "infinite tMax is supported");
        ray = {{0, 2, 0}, {0, 1, 0}};
        check(!intersectPlane(ray, plane, 0.0F, 100.0F, hit),
              "plane behind the origin with tMin >= 0 misses");
        check(!intersectPlane(ray, Plane{{0, 0, 0}, {0, 0, 0}}, 0.0F, 100.0F, hit),
              "plane with zero normal is rejected");
        ray = {{0, 2, 0}, {0, -1, 0}};
        check(!intersectPlane(ray, Plane{{0, 0, 0}, {0, std::numeric_limits<float>::infinity(), 0}},
                              0.0F, 100.0F, hit),
              "plane with non-finite normal is rejected");
        check(!intersectPlane({{0, 0, 0}, {0, -2, 0}}, plane, 0.0F, 100.0F, hit),
              "unnormalized ray direction is rejected");
    }

    std::printf("Sphere intersection\n");
    {
        const Sphere sphere{{0, 0, 0}, 1.0F};
        Ray ray = {{0, 0, 5}, {0, 0, -1}};
        RayHit hit;
        check(intersectSphere(ray, sphere, 0.0F, 100.0F, hit) && near(hit.t, 4.0F) &&
                  nearVec3(hit.point, {0, 0, 1}) &&
                  nearVec3(hit.geometricNormal, {0, 0, 1}) && hit.frontFace,
              "sphere returns the nearest intersection and outward normal");
        check(intersectSphere(ray, sphere, 5.0F, 100.0F, hit) && near(hit.t, 6.0F) &&
                  nearVec3(hit.point, {0, 0, -1}) && hit.frontFace == false,
              "when near root is before tMin the far root is considered");
        check(!intersectSphere(ray, sphere, 0.0F, 3.999F, hit) && emptyHit(hit),
              "sphere hit beyond tMax is rejected");
        ray = {{0, 1, 5}, {0, 0, -1}};
        check(intersectSphere(ray, sphere, 0.0F, 100.0F, hit) && near(hit.t, 5.0F) &&
                  nearVec3(hit.point, {0, 1, 0}),
              "tangent ray hits with zero discriminant");
        ray = {{0, 2, 5}, {0, 0, -1}};
        check(!intersectSphere(ray, sphere, 0.0F, 100.0F, hit) && emptyHit(hit),
              "ray passing above the sphere misses");
        ray = {{0, 0, 0}, {0, 0, 1}};
        check(intersectSphere(ray, sphere, 0.0F, 100.0F, hit) && near(hit.t, 1.0F) &&
                  nearVec3(hit.point, {0, 0, 1}) && hit.frontFace == false,
              "ray starting inside the sphere exits through the positive root");
        ray = {{0, 0, -5}, {0, 0, -1}};
        check(!intersectSphere(ray, sphere, 0.0F, 100.0F, hit),
              "sphere behind the origin misses");
        ray = {{0, 0, 5}, {0, 0, -1}};
        check(intersectSphere(ray, sphere, 4.0F, 4.0F, hit) && near(hit.t, 4.0F),
              "sphere hit respects inclusive boundaries");
        check(near(length(hit.geometricNormal), 1.0F, 1.0e-5F),
              "sphere geometric normal is unit length");
        check(!intersectSphere(ray, {{0, 0, 0}, 0.0F}, 0.0F, 100.0F, hit) &&
                  !intersectSphere(ray, {{0, 0, 0}, -1.0F}, 0.0F, 100.0F, hit),
              "zero or negative sphere radius is rejected");
        check(!intersectSphere(ray, {{0, 0, 0}, std::numeric_limits<float>::infinity()}, 0.0F,
                               100.0F, hit),
              "non-finite sphere radius is rejected");
        check(!intersectSphere(ray, {{std::numeric_limits<float>::quiet_NaN(), 0, 0}, 1.0F}, 0.0F,
                               100.0F, hit),
              "non-finite sphere center is rejected");
        check(!intersectSphere(ray, sphere, 0.0F, std::numeric_limits<float>::quiet_NaN(), hit),
              "NaN tMax is rejected");
    }

    std::printf("Triangle intersection\n");
    {
        const Triangle triangle{{0, 0, 0}, {1, 0, 0}, {0, 1, 0}};
        Ray ray = {{0.25F, 0.25F, 1}, {0, 0, -1}};
        RayHit hit;
        check(intersectTriangle(ray, triangle, 0.0F, 100.0F, hit) && near(hit.t, 1.0F) &&
                  nearVec3(hit.point, {0.25F, 0.25F, 0}) &&
                  nearVec3(hit.geometricNormal, {0, 0, 1}) && near(hit.u, 0.25F) &&
                  near(hit.v, 0.25F) && hit.frontFace,
              "triangle hit records t, point, normal, barycentrics and frontFace");
        ray = {{0.25F, 0.25F, -1}, {0, 0, 1}};
        check(intersectTriangle(ray, triangle, 0.0F, 100.0F, hit) && near(hit.t, 1.0F) &&
                  near(hit.u, 0.25F) && near(hit.v, 0.25F) && hit.frontFace == false &&
                  nearVec3(hit.geometricNormal, {0, 0, 1}),
              "back-facing triangle is double sided and keeps its winding normal");
        ray = {{0.8F, 0.8F, 1}, {0, 0, -1}};
        check(!intersectTriangle(ray, triangle, 0.0F, 100.0F, hit) && emptyHit(hit),
              "ray outside barycentric region misses and clears the hit");
        ray = {{0.5F, 0, 1}, {0, 0, -1}};
        check(intersectTriangle(ray, triangle, 0.0F, 100.0F, hit) && near(hit.u, 0.5F) &&
                  near(hit.v, 0.0F),
              "point on edge a-b is accepted");
        ray = {{0.5F, 0.5F, 1}, {0, 0, -1}};
        check(intersectTriangle(ray, triangle, 0.0F, 100.0F, hit) &&
                  near(hit.u + hit.v, 1.0F),
              "point on edge b-c is accepted");
        ray = {{0, 0, 1}, {0, 0, -1}};
        check(intersectTriangle(ray, triangle, 0.0F, 100.0F, hit) && near(hit.t, 1.0F),
              "vertex hit is accepted");
        ray = {{0.25F, 0.25F, 1}, {0, 0, -1}};
        check(intersectTriangle(ray, triangle, 1.0F, 1.0F, hit),
              "triangle t bounds are inclusive");
        check(!intersectTriangle(ray, triangle, 0.0F, 0.999F, hit) && emptyHit(hit),
              "triangle hit beyond tMax is rejected");
        check(!intersectTriangle(ray, triangle, 1.001F, 2.0F, hit),
              "triangle hit before tMin is rejected");
        ray = {{0.25F, 0.25F, 1}, {1, 0, 0}};
        check(!intersectTriangle(ray, triangle, 0.0F, 100.0F, hit),
              "ray parallel to triangle plane misses");
        check(!intersectTriangle({ray.origin, {0, 0, -1}},
                                 Triangle{{0, 0, 0}, {1, 0, 0}, {2, 0, 0}}, 0.0F, 100.0F, hit),
              "collinear degenerate triangle is rejected");
        check(!intersectTriangle({ray.origin, {0, 0, -1}},
                                 Triangle{{0, 0, 0}, {1, 0, 0}, {0, 1, std::numeric_limits<float>::quiet_NaN()}},
                                 0.0F, 100.0F, hit),
              "non-finite triangle vertex is rejected");
        check(!intersectTriangle({ray.origin, {0, 0, -2}}, triangle, 0.0F, 100.0F, hit),
              "unnormalized ray is rejected by triangle intersection");
        const Triangle scaled{{0, 0, 0}, {2, 0, 0}, {0, 2, 0}};
        ray = {{0.5F, 0.5F, 1}, {0, 0, -1}};
        check(intersectTriangle(ray, scaled, 0.0F, 100.0F, hit) && near(hit.u, 0.25F) &&
                  near(hit.v, 0.25F) && near(length(hit.geometricNormal), 1.0F, 1.0e-5F),
              "scaled triangle barycentrics stay normalized and geometric normal is unit length");
    }

    std::printf("RayScene: world transforms, filtering and nearest hits\n");
    {
        Scene scene;
        const std::size_t meshIndex = scene.addMesh(unitTriangle(3));
        MeshInstance instance;
        instance.name = "translated";
        instance.meshIndex = meshIndex;
        instance.transform = Mat4::translation({10, 0, 0});
        scene.addInstance(instance);

        RayScene accel;
        check(accel.build(scene) && !accel.empty() && accel.triangleCount() == 1 &&
                  accel.nodeCount() == 1 && accel.maxDepth() == 0,
              "single triangle builds one leaf and reports structure sizes");
        Ray ray;
        makeRayDirection({10.25F, 0.25F, 1}, {0, 0, -1}, ray);
        RayHit hit;
        check(accel.intersect(ray, 0.0F, 100.0F, hit) && near(hit.t, 1.0F) &&
                  nearVec3(hit.point, {10.25F, 0.25F, 0}) && near(hit.u, 0.25F) &&
                  near(hit.v, 0.25F) && nearVec3(hit.geometricNormal, {0, 0, 1}) &&
                  hit.instanceIndex == 0 && hit.triangleIndex == 0 && hit.materialIndex == 3,
              "instance transform moves triangles into world space and keeps indices");
        check(accel.occluded(ray, 0.0F, 100.0F) && !accel.occluded(ray, 0.0F, 0.999F),
              "occluded agrees with the hit range");
        check(!accel.intersect({{0.25F, 0.25F, 1}, {0, 0, -1}}, 0.0F, 100.0F, hit) &&
                  emptyHit(hit),
              "untransformed mesh position is no longer hit");
        check(!accel.intersect({{10.25F, 0.25F, 1}, {0, 0, -2}}, 0.0F, 100.0F, hit),
              "RayScene rejects invalid rays too");
        check(!accel.occluded(ray, 5.0F, 1.0F), "occluded rejects reversed ranges");

        MeshInstance hidden = instance;
        hidden.visible = false;
        Scene hiddenScene;
        hiddenScene.addMesh(unitTriangle(0));
        hiddenScene.addInstance(hidden);
        RayScene hiddenAccel;
        check(!hiddenAccel.build(hiddenScene) && hiddenAccel.empty() &&
                  hiddenAccel.triangleCount() == 0 && hiddenAccel.nodeCount() == 0 &&
                  hiddenAccel.maxDepth() == 0,
              "invisible instances are ignored and an empty build reports failure");
        RayHit miss;
        check(!hiddenAccel.intersect(ray, 0.0F, 100.0F, miss) && emptyHit(miss) &&
                  !hiddenAccel.occluded(ray, 0.0F, 100.0F),
              "empty RayScene returns misses and an empty hit");

        Scene invalidScene;
        MeshInstance invalid;
        invalid.meshIndex = 99;
        invalidScene.addInstance(invalid);
        check(!hiddenAccel.build(invalidScene) && hiddenAccel.triangleCount() == 0,
              "instance with an invalid mesh index is skipped");

        Scene nonFiniteScene;
        Mesh mixed;
        addTriangle(mixed, {0, 0, 0}, {1, 0, 0}, {0, 1, 0}, 0);
        addTriangle(mixed, {0, 0, 0}, {1, 0, 0},
                    {0, std::numeric_limits<float>::quiet_NaN(), 0}, 1);
        const std::size_t mixedIndex = nonFiniteScene.addMesh(mixed);
        MeshInstance mixedInstance;
        mixedInstance.meshIndex = mixedIndex;
        nonFiniteScene.addInstance(mixedInstance);
        RayScene mixedAccel;
        check(mixedAccel.build(nonFiniteScene) && mixedAccel.triangleCount() == 1,
              "non-finite transformed vertices are skipped during build");

        Scene stackScene;
        Mesh quad;
        addTriangle(quad, {0, 0, 0}, {2, 0, 0}, {0, 2, 0}, 7);
        addTriangle(quad, {2, 0, 0}, {2, 2, 0}, {0, 2, 0}, 7);
        const std::size_t quadIndex = stackScene.addMesh(quad);
        MeshInstance farInstance;
        farInstance.name = "far";
        farInstance.meshIndex = quadIndex;
        farInstance.transform = Mat4::translation({0, 0, -5});
        stackScene.addInstance(farInstance);
        MeshInstance nearInstance;
        nearInstance.name = "near";
        nearInstance.meshIndex = quadIndex;
        nearInstance.transform = Mat4::translation({0, 0, -2});
        stackScene.addInstance(nearInstance);
        RayScene multi;
        check(multi.build(stackScene) && multi.triangleCount() == 4 && multi.nodeCount() > 0,
              "two instances of a two-triangle mesh expand to four world triangles");
        Ray down;
        makeRayDirection({0.25F, 0.25F, 0}, {0, 0, -1}, down);
        RayHit nearest;
        check(multi.intersect(down, 0.0F, 100.0F, nearest) && near(nearest.t, 2.0F) &&
                  nearest.instanceIndex == 1 && nearest.triangleIndex == 0 &&
                  nearest.materialIndex == 7 && nearVec3(nearest.point, {0.25F, 0.25F, -2}),
              "nearest hit wins even when the farther instance was inserted first");
        check(!multi.intersect(down, 0.0F, 1.5F, nearest) && emptyHit(nearest),
              "range-limited RayScene query misses both instances");
        check(multi.intersect(down, 2.5F, 100.0F, nearest) && near(nearest.t, 5.0F) &&
                  nearest.instanceIndex == 0,
              "tMin skips the nearer instance and returns the farther one");
        Ray up;
        makeRayDirection({0.25F, 0.25F, -10}, {0, 0, 1}, up);
        check(multi.intersect(up, 0.0F, 100.0F, nearest) && near(nearest.t, 5.0F) &&
                  nearest.instanceIndex == 0,
              "nearest selection depends on ray direction, not insertion order");
        check(multi.occluded(down, 0.0F, 100.0F) && !multi.occluded(down, 0.0F, 1.5F) &&
                  multi.occluded(down, 2.5F, 100.0F) && !multi.occluded(down, 2.5F, 4.5F),
              "occluded respects all range and depth ordering cases");
    }

    std::printf("RayScene: BVH correctness against brute-force triangles\n");
    {
        Scene scene;
        Mesh stack;
        constexpr int kLayers = 64;
        for (int layer = 0; layer < kLayers; ++layer)
        {
            const float z = -1.0F - 0.25F * static_cast<float>(layer);
            addTriangle(stack, {-1, -1, z}, {1, -1, z}, {0, 1, z}, layer);
        }
        const std::size_t meshIndex = scene.addMesh(stack);
        MeshInstance instance;
        instance.meshIndex = meshIndex;
        scene.addInstance(instance);

        RayScene accel;
        check(accel.build(scene) && accel.triangleCount() == static_cast<std::size_t>(kLayers) &&
                  accel.nodeCount() > 1 && accel.maxDepth() > 0,
              "64 stacked triangles build a multi-node BVH");

        Ray ray;
        makeRayDirection({0, 0, 5}, {0, 0, -1}, ray);
        RayHit hit;
        check(accel.intersect(ray, 0.0F, 100.0F, hit) && near(hit.t, 6.0F) &&
                  hit.triangleIndex == 0 && hit.materialIndex == 0 &&
                  nearVec3(hit.point, {0, 0, -1}),
              "ray from above reports the top layer as nearest");
        check(accel.intersect(ray, 6.0F, 6.0F, hit) && near(hit.t, 6.0F),
              "BVH nearest hit preserves inclusive range boundaries");
        check(!accel.occluded(ray, 0.0F, 5.99F) && accel.occluded(ray, 0.0F, 6.0F),
              "BVH occlusion pruning respects tMax");
        makeRayDirection({0, 0, -30}, {0, 0, 1}, ray);
        check(accel.intersect(ray, 0.0F, 100.0F, hit) && hit.materialIndex == kLayers - 1 &&
                  near(hit.t, 13.25F),
              "ray from below reports the bottom layer first");

        auto bruteForce = [&stack](const Ray &query, float tMin, float tMax)
        {
            RayHit best;
            bool found = false;
            for (std::size_t i = 0; i < stack.faces.size(); ++i)
            {
                const Face &face = stack.faces[i];
                const Triangle triangle{face.vertices[0].position, face.vertices[1].position,
                                        face.vertices[2].position};
                RayHit candidate;
                if (intersectTriangle(query, triangle, tMin, tMax, candidate) &&
                    (!found || candidate.t < best.t))
                {
                    candidate.materialIndex = face.materialIndex;
                    candidate.triangleIndex = static_cast<int>(i);
                    best = candidate;
                    found = true;
                }
            }
            if (!found)
            {
                best = RayHit{};
            }
            best.hit = found;
            return best;
        };

        bool allAgree = true;
        float maxDelta = 0.0F;
        for (int iy = -4; iy <= 4; ++iy)
        {
            for (int ix = -4; ix <= 4; ++ix)
            {
                Ray probe;
                makeRayDirection({static_cast<float>(ix) * 0.15F,
                                  static_cast<float>(iy) * 0.15F, 4.0F},
                                 {0, 0, -1}, probe);
                const RayHit expected = bruteForce(probe, 0.5F, 100.0F);
                const bool got = accel.intersect(probe, 0.5F, 100.0F, hit);
                if (got != expected.hit || got != accel.occluded(probe, 0.5F, 100.0F))
                {
                    allAgree = false;
                    continue;
                }
                if (got)
                {
                    maxDelta = std::max(maxDelta, std::fabs(hit.t - expected.t));
                    if (!near(hit.t, expected.t, 1.0e-4F) ||
                        hit.materialIndex != expected.materialIndex ||
                        hit.triangleIndex != expected.triangleIndex ||
                        !nearVec3(hit.point, expected.point, 1.0e-3F))
                    {
                        allAgree = false;
                    }
                }
            }
        }
        check(allAgree,
              "all 81 probe rays agree with brute force on nearest t, index and point");
        check(maxDelta <= 1.0e-4F, "BVH nearest t matches brute force within tolerance");
        makeRayDirection({2, 2, 4}, {0, 0, -1}, ray);
        check(!accel.intersect(ray, 0.0F, 100.0F, hit) && emptyHit(hit) &&
                  !accel.occluded(ray, 0.0F, 100.0F),
              "ray outside the BVH bounds is rejected without a hit");

        accel.clear();
        check(accel.empty() && accel.triangleCount() == 0 && accel.nodeCount() == 0 &&
                  accel.maxDepth() == 0 && !accel.intersect(ray, 0.0F, 100.0F, hit) &&
                  !accel.occluded(ray, 0.0F, 100.0F),
              "clear drops all geometry and invalidates queries");

        check(accel.build(scene) && accel.triangleCount() == static_cast<std::size_t>(kLayers) &&
                  accel.nodeCount() > 1,
              "a cleared RayScene can be rebuilt from the same Scene");
    }

    return g_failures;
}
