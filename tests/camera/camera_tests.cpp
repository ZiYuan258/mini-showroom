#include "scene/CameraController.h"

#include <cmath>
#include <cstdio>
#include <limits>

namespace
{
    int g_failures = 0;
    constexpr float kPi = 3.14159265358979323846F;
    constexpr float kDegToRad = kPi / 180.0F;

    void check(bool ok, const char *name)
    {
        std::printf("  [%s] %s\n", ok ? "PASS" : "FAIL", name);
        if (!ok)
        {
            ++g_failures;
        }
    }

    bool near(float a, float b, float eps = 1.0E-4F)
    {
        return std::fabs(a - b) <= eps;
    }

    bool nearVec3(const Vec3 &a, const Vec3 &b, float eps = 1.0E-4F)
    {
        return near(a.x, b.x, eps) && near(a.y, b.y, eps) && near(a.z, b.z, eps);
    }

    bool samePose(const CameraPose &a, const CameraPose &b)
    {
        return nearVec3(a.eye, b.eye, 1.0E-6F) && near(a.yaw, b.yaw, 1.0E-6F) &&
               near(a.pitch, b.pitch, 1.0E-6F);
    }

    Camera makeM18Camera()
    {
        Camera camera;
        camera.eye = {0.0F, 2.45F, 5.85F};
        camera.target = {0.0F, 1.20F, -0.60F};
        camera.fovYRadians = 77.0F * kDegToRad;
        return camera;
    }

    RoamInput none()
    {
        return RoamInput{};
    }
} // namespace

int runCameraTests()
{
    g_failures = 0;
    const Camera m18 = makeM18Camera();

    std::printf("Camera roaming: pose from an existing camera\n");
    {
        Camera camera = m18;
        CameraController controller(camera);
        check(nearVec3(controller.pose().eye, camera.eye) && near(controller.pose().yaw, 0.0F),
              "constructor keeps home eye and recovers yaw 0");
        const float expectedPitch = std::atan2(-1.25F, 6.45F);
        check(near(controller.pose().pitch, expectedPitch),
              "constructor recovers the M18 downward pitch");
        const Vec3 forward = CameraController::forwardFromAngles(controller.pose().yaw,
                                                                 controller.pose().pitch);
        const Vec3 targetDirection = normalize(camera.target - camera.eye);
        check(nearVec3(forward, targetDirection) && near(length(forward), 1.0F),
              "recovered angles prescribe the original unit camera target");
        const Vec3 cardinals[4] = {{0.0F, 0.0F, -1.0F}, {1.0F, 0.0F, 0.0F}, {0.0F, 0.0F, 1.0F}, {-1.0F, 0.0F, 0.0F}};
        const float yaws[4] = {0.0F, kPi * 0.5F, kPi, -kPi * 0.5F};
        bool cardinalsOk = true;
        for (int i = 0; i < 4; ++i)
        {
            cardinalsOk = cardinalsOk &&
                          nearVec3(CameraController::forwardFromAngles(yaws[i], 0.0F),
                                   cardinals[i]);
        }
        check(cardinalsOk, "forwardFromAngles maps yaw 0/90/180/-90 to -Z/+X/+Z/-X");
    }

    std::printf("Camera roaming: WASD / QE translation\n");
    {
        Camera camera = m18;
        CameraController controller(camera);
        check(!controller.update(none(), 0.5F, camera) &&
                  samePose(controller.pose(), controller.home()),
              "no input returns false and leaves the pose untouched");

        RoamInput input = none();
        input.forward = true;
        check(controller.update(input, 0.5F, camera) &&
                  nearVec3(controller.pose().eye, {0.0F, 2.45F, 4.65F}),
              "W moves 1.2 m along horizontal forward and keeps height");
        controller.reset(camera);

        input = none();
        input.backward = true;
        CameraPose awayFromWall = controller.home();
        awayFromWall.eye.z = 4.0F;
        controller.setPose(awayFromWall, camera);
        check(controller.update(input, 0.5F, camera) &&
                  nearVec3(controller.pose().eye, {0.0F, 2.45F, 5.20F}),
              "S moves opposite to forward");
        controller.reset(camera);

        input = none();
        input.strafeLeft = true;
        check(controller.update(input, 0.5F, camera) &&
                  nearVec3(controller.pose().eye, {-1.20F, 2.45F, 5.85F}),
              "A strafes to camera-left (-X at yaw 0)");
        controller.reset(camera);

        input = none();
        input.strafeRight = true;
        check(controller.update(input, 0.5F, camera) &&
                  nearVec3(controller.pose().eye, {1.20F, 2.45F, 5.85F}),
              "D strafes to camera-right (+X at yaw 0)");
        controller.reset(camera);

        input = none();
        input.descend = true;
        check(controller.update(input, 0.5F, camera) &&
                  nearVec3(controller.pose().eye, {0.0F, 1.25F, 5.85F}),
              "Q descends 1.2 m without changing depth");
        controller.reset(camera);

        input = none();
        input.ascend = true;
        check(controller.update(input, 0.5F, camera) &&
                  nearVec3(controller.pose().eye, {0.0F, 3.65F, 5.85F}),
              "E ascends 1.2 m without changing depth");
        controller.reset(camera);

        input = none();
        input.forward = true;
        input.strafeRight = true;
        const bool diagonalMoved = controller.update(input, 0.5F, camera);
        const float diagonal = 1.20F / std::sqrt(2.0F);
        check(diagonalMoved &&
                  nearVec3(controller.pose().eye, {diagonal, 2.45F, 5.85F - diagonal}),
              "W+D moves diagonally at the same 1.2 m total distance");
        controller.reset(camera);
    }

    std::printf("Camera roaming: opposing keys and pitch-independent walking\n");
    {
        Camera camera = m18;
        CameraController controller(camera);
        RoamInput input = none();
        input.forward = true;
        input.backward = true;
        check(!controller.update(input, 0.5F, camera) &&
                  samePose(controller.pose(), controller.home()),
              "W and S cancel to no motion");
        input = none();
        input.strafeLeft = true;
        input.strafeRight = true;
        check(!controller.update(input, 0.5F, camera),
              "A and D cancel to no strafe");
        input = none();
        input.ascend = true;
        input.descend = true;
        check(!controller.update(input, 0.5F, camera), "E and Q cancel vertically");

        CameraPose tilted;
        tilted.eye = {0.0F, 1.5F, 0.0F};
        tilted.yaw = 0.0F;
        tilted.pitch = -30.0F * kDegToRad;
        controller.setPose(tilted, camera);
        input = none();
        input.forward = true;
        check(controller.update(input, 0.5F, camera) &&
                  near(camera.eye.y, 1.5F) &&
                  nearVec3(camera.eye, {0.0F, 1.5F, -1.20F}),
              "W keeps 2.4 m/s on the ground plane while looking down 30 degrees");
    }

    std::printf("Camera roaming: arrow-key orientation\n");
    {
        Camera camera = m18;
        CameraController controller(camera);
        RoamInput input = none();
        input.turnRight = true;
        check(controller.update(input, 0.5F, camera) &&
                  near(controller.pose().yaw, kPi * 0.25F, 1.0E-5F) &&
                  nearVec3(camera.target - camera.eye,
                           CameraController::forwardFromAngles(kPi * 0.25F,
                                                               controller.pose().pitch)),
              "right arrow turns right by 45 degrees in 0.5 s");
        controller.reset(camera);

        input = none();
        input.turnLeft = true;
        check(controller.update(input, 0.5F, camera) &&
                  near(controller.pose().yaw, -kPi * 0.25F, 1.0E-5F),
              "left arrow turns left by 45 degrees in 0.5 s");
        controller.reset(camera);
        const float homePitch = controller.pose().pitch;

        input = none();
        input.lookUp = true;
        check(controller.update(input, 0.5F, camera) &&
                  near(controller.pose().pitch, homePitch + 35.0F * kDegToRad),
              "up arrow raises pitch by 35 degrees in 0.5 s");
        controller.reset(camera);

        input = none();
        input.lookDown = true;
        check(controller.update(input, 0.5F, camera) &&
                  near(controller.pose().pitch, homePitch - 35.0F * kDegToRad),
              "down arrow lowers pitch by 35 degrees in 0.5 s");
        controller.reset(camera);

        input = none();
        input.lookUp = true;
        controller.update(input, 10.0F, camera);
        check(near(controller.pose().pitch, 80.0F * kDegToRad, 1.0E-5F),
              "sustained up look clamps pitch at +80 degrees");
        controller.reset(camera);
        input = none();
        input.lookDown = true;
        controller.update(input, 10.0F, camera);
        check(near(controller.pose().pitch, -80.0F * kDegToRad, 1.0E-5F),
              "sustained down look clamps pitch at -80 degrees");
        controller.reset(camera);

        input = none();
        input.turnRight = true;
        controller.setPose(CameraPose{{0.0F, 2.45F, 5.85F}, 0.0F, 0.0F}, camera);
        controller.update(input, 5.0F, camera);
        check(near(controller.pose().yaw, kPi * 0.5F) &&
                  nearVec3(camera.target - camera.eye, {1.0F, 0.0F, 0.0F}),
              "yaw wraps after 450 degrees and faces +X");
    }

    std::printf("Camera roaming: room bounds and invalid frames\n");
    {
        Camera camera = m18;
        CameraController controller(camera);
        CameraPose start = controller.pose();
        start.eye = {0.0F, 1.5F, -5.80F};
        controller.setPose(start, camera);
        RoamInput input = none();
        input.forward = true;
        const bool hitWall = controller.update(input, 0.5F, camera);
        check(hitWall && near(controller.pose().eye.z, -5.85F),
              "walking into the back wall clamps z at -5.85");
        check(!controller.update(input, 0.5F, camera) &&
                  near(controller.pose().eye.z, -5.85F),
              "pushing into an already saturated bound returns false");

        CameraPose low;
        low.eye = {-5.80F, 0.40F, -5.80F};
        controller.setPose(low, camera);
        input = none();
        input.strafeLeft = true;
        input.descend = true;
        controller.update(input, 1.0F, camera);
        check(near(controller.pose().eye.x, -5.85F) &&
                  near(controller.pose().eye.y, 0.35F) &&
                  near(controller.pose().eye.z, -5.80F),
              "minimum bounds clamp x -5.85 and floor y 0.35");

        CameraPose high;
        high.eye = {5.80F, 4.60F, 5.80F};
        controller.setPose(high, camera);
        input = none();
        input.strafeRight = true;
        input.ascend = true;
        controller.update(input, 1.0F, camera);
        check(near(controller.pose().eye.x, 5.85F) &&
                  near(controller.pose().eye.y, 4.65F) &&
                  near(controller.pose().eye.z, 5.80F),
              "maximum bounds clamp x 5.85 and ceiling y 4.65");

        controller.reset(camera);
        input = none();
        input.forward = true;
        const bool invalidZero = controller.update(input, 0.0F, camera);
        const bool invalidNegative = controller.update(input, -1.0F, camera);
        const bool invalidNaN =
            controller.update(input, std::numeric_limits<float>::quiet_NaN(), camera);
        const bool invalidInf =
            controller.update(input, std::numeric_limits<float>::infinity(), camera);
        check(!invalidZero && !invalidNegative && !invalidNaN && !invalidInf &&
                  samePose(controller.pose(), controller.home()),
              "zero, negative, NaN and infinity deltas are no-ops");
    }

    std::printf("Camera roaming: reset, tour hooks and lens preservation\n");
    {
        Camera camera = m18;
        CameraController controller(camera);
        RoamInput input = none();
        input.forward = true;
        input.turnRight = true;
        controller.update(input, 0.5F, camera);
        check(!samePose(controller.pose(), controller.home()) &&
                  controller.reset(camera) && samePose(controller.pose(), controller.home()) &&
                  nearVec3(camera.eye, m18.eye),
              "reset returns the moved camera to the exact home pose");
        check(!controller.reset(camera), "reset at home reports no change");

        input = none();
        input.forward = true;
        input.turnRight = true;
        input.reset = true;
        const bool resetWon = controller.update(input, 0.5F, camera);
        check(!resetWon && samePose(controller.pose(), controller.home()),
              "R reset overrides simultaneous move inputs even when already home");

        CameraPose stop;
        stop.eye = {1.25F, 1.80F, -2.75F};
        stop.yaw = -35.0F * kDegToRad;
        stop.pitch = 12.0F * kDegToRad;
        controller.setPose(stop, camera);
        const Vec3 expectedTarget =
            stop.eye + CameraController::forwardFromAngles(stop.yaw, stop.pitch);
        check(samePose(controller.pose(), stop) &&
                  nearVec3(camera.eye, stop.eye) &&
                  nearVec3(camera.target, expectedTarget) &&
                  nearVec3(camera.up, {0.0F, 1.0F, 0.0F}),
              "setPose writes an exact tour stop with unit look direction and world up");

        const float fovBefore = camera.fovYRadians;
        const float aspectBefore = camera.aspect;
        const float nearBefore = camera.nearZ;
        const float farBefore = camera.farZ;
        input = none();
        input.turnLeft = true;
        input.strafeLeft = true;
        const bool lensMoved = controller.update(input, 0.25F, camera);
        check(lensMoved && camera.fovYRadians == fovBefore && camera.aspect == aspectBefore &&
                  camera.nearZ == nearBefore && camera.farZ == farBefore &&
                  nearVec3(camera.target - camera.eye,
                           CameraController::forwardFromAngles(controller.pose().yaw,
                                                               controller.pose().pitch)) &&
                  near(length(camera.target - camera.eye), 1.0F) &&
                  nearVec3(camera.up, {0.0F, 1.0F, 0.0F}),
              "motion preserves lens fields and keeps a unit target with world up");
    }

    return g_failures;
}
