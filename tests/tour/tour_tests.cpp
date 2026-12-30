#include "nav/TourPlayer.h"
#include "nav/TourRoute.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <limits>
#include <set>

namespace
{
    int g_failures = 0;
    constexpr float kPi = 3.14159265358979323846F;
    constexpr float kDegToRad = kPi / 180.0F;

    void check(bool ok, const char *name)
    {
        std::printf("  [%s] %s\n", ok ? "PASS" : "FAIL", name);
        if (!ok)
            ++g_failures;
    }

    bool near(float a, float b, float eps = 1.0E-4F)
    {
        return std::fabs(a - b) <= eps;
    }

    bool nearVec3(const Vec3 &a, const Vec3 &b, float eps = 1.0E-4F)
    {
        return near(a.x, b.x, eps) && near(a.y, b.y, eps) && near(a.z, b.z, eps);
    }

    bool finiteVec3(const Vec3 &v)
    {
        return std::isfinite(v.x) && std::isfinite(v.y) && std::isfinite(v.z);
    }

    bool samePose(const CameraPose &a, const CameraPose &b, float eps = 1.0E-5F)
    {
        return nearVec3(a.eye, b.eye, eps) && near(a.yaw, b.yaw, eps) &&
               near(a.pitch, b.pitch, eps);
    }

    bool poseLooksAt(const CameraPose &pose, const Vec3 &target)
    {
        const Vec3 forward = CameraController::forwardFromAngles(pose.yaw, pose.pitch);
        const Vec3 expected = normalize(target - pose.eye);
        return near(length(forward), 1.0F) && nearVec3(forward, expected, 2.0E-4F);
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

int runTourTests()
{
    g_failures = 0;
    const TourRoute &gallery = galleryTourRoute();
    const std::vector<TourWaypoint> &waypoints = galleryTourWaypoints();

    std::printf("Tour route: cubic Bezier basis\n");
    {
        const CubicBezierCurve curve{{0, 0, 0}, {1, 0, 0}, {2, 1, 0}, {3, 1, 0}};
        check(nearVec3(curve.pointAt(0.0F), curve.p0) &&
                  nearVec3(curve.pointAt(1.0F), curve.p3),
              "P(0)=P0 and P(1)=P3 for a cubic Bezier");
        check(nearVec3(curve.pointAt(0.5F), {1.5F, 0.5F, 0.0F}),
              "Bernstein weights give the known midpoint (1.5, 0.5, 0)");
        check(nearVec3(curve.pointAt(-2.0F), curve.p0) &&
                  nearVec3(curve.pointAt(3.0F), curve.p3) &&
                  nearVec3(curve.pointAt(std::numeric_limits<float>::quiet_NaN()), curve.p0),
              "out-of-range and NaN t are clamped/guarded to valid endpoints");
        check(nearVec3(curve.derivativeAt(0.0F), {3, 0, 0}) &&
                  nearVec3(curve.derivativeAt(1.0F), {3, 0, 0}) &&
                  nearVec3(curve.derivativeAt(0.5F), {3, 1.5F, 0}),
              "derivative endpoints and midpoint match 3(P1-P0), 3(P2-P1), 3(P3-P2)");
    }

    std::printf("Tour route: gallery loop structure and continuity\n");
    {
        check(waypoints.size() == 8 && gallery.stopCount() == 8 &&
                  gallery.segmentCount() == 8 && gallery.eyeSegments.size() == 8 &&
                  gallery.targetSegments.size() == 8,
              "gallery has 8 waypoints, 8 stops and 8 eye/target Bezier segments");
        std::set<std::string> ids;
        bool labelsOk = true;
        for (const TourStop &stop : gallery.stops)
        {
            ids.insert(stop.id);
            labelsOk = labelsOk && !stop.id.empty() && !stop.label.empty();
        }
        check(ids.size() == 8 && labelsOk,
              "eight stops have unique ids and non-empty labels");

        Camera m18 = makeM18Camera();
        CameraController homeController(m18);
        check(samePose(gallery.stops[0].pose, homeController.home()),
              "stop 0 is the exact M19 home pose");

        bool endpointsOk = true;
        bool targetsOk = true;
        for (std::size_t i = 0; i < gallery.stopCount(); ++i)
        {
            const std::size_t next = (i + 1) % gallery.stopCount();
            endpointsOk = endpointsOk &&
                          nearVec3(gallery.eyeSegments[i].p0, gallery.stops[i].pose.eye, 1e-5F) &&
                          nearVec3(gallery.eyeSegments[i].p3, gallery.stops[next].pose.eye, 1e-5F);
            targetsOk = targetsOk &&
                        nearVec3(gallery.targetSegments[i].p0, waypoints[i].target, 1e-5F) &&
                        nearVec3(gallery.targetSegments[i].p3, waypoints[next].target, 1e-5F);
        }
        check(endpointsOk, "every eye segment starts/ends on its two absolute stops");
        check(targetsOk, "every target segment starts/ends on the ordered look-at waypoints");
        check(nearVec3(gallery.eyeSegments[7].p3, gallery.stops[0].pose.eye, 1e-5F) &&
                  nearVec3(gallery.targetSegments[7].p3, waypoints[0].target, 1e-5F),
              "last segment closes back onto stop 0 eye and target");

        bool eyeC1 = true;
        bool targetC1 = true;
        bool posesAtStops = true;
        for (std::size_t i = 0; i < gallery.segmentCount(); ++i)
        {
            const std::size_t next = (i + 1) % gallery.segmentCount();
            eyeC1 = eyeC1 && nearVec3(gallery.eyeSegments[i].derivativeAt(1.0F),
                                      gallery.eyeSegments[next].derivativeAt(0.0F), 2e-4F);
            targetC1 = targetC1 && nearVec3(gallery.targetSegments[i].derivativeAt(1.0F),
                                            gallery.targetSegments[next].derivativeAt(0.0F), 2e-4F);
            posesAtStops = posesAtStops &&
                           samePose(gallery.poseAt(i, 0.0F), gallery.stops[i].pose, 5e-4F) &&
                           samePose(gallery.poseAt(i, 1.0F), gallery.stops[next].pose, 5e-4F) &&
                           poseLooksAt(gallery.stops[i].pose, waypoints[i].target);
        }
        check(eyeC1, "catmull-Rom handles match eye derivatives at all 8 joins (C1)");
        check(targetC1, "look-at control polygon is also C1 at all 8 joins");
        check(posesAtStops,
              "poseAt endpoints/stop poses all look at their waypoint targets with unit forward");

        bool finiteInside = true;
        bool outsidePlinth = true;
        bool poseSafe = true;
        float minimumEllipse = std::numeric_limits<float>::infinity();
        for (std::size_t i = 0; i < gallery.segmentCount(); ++i)
        {
            for (int k = 0; k <= 64; ++k)
            {
                const float t = static_cast<float>(k) / 64.0F;
                const Vec3 eye = gallery.eyeAt(i, t);
                const CameraPose pose = gallery.poseAt(i, t);
                finiteInside = finiteInside && finiteVec3(eye) &&
                               std::fabs(eye.x) <= 5.85F && eye.y >= 0.35F &&
                               eye.y <= 4.65F && std::fabs(eye.z) <= 5.85F;
                const float ellipse = (eye.x * eye.x) / (3.2F * 3.2F) +
                                      (eye.z * eye.z) / (2.2F * 2.2F);
                minimumEllipse = std::min(minimumEllipse, ellipse);
                outsidePlinth = outsidePlinth && ellipse > 1.2F;
                const Vec3 forward =
                    CameraController::forwardFromAngles(pose.yaw, pose.pitch);
                poseSafe = poseSafe && finiteVec3(pose.eye) && std::isfinite(pose.yaw) &&
                           std::isfinite(pose.pitch) && near(length(forward), 1.0F, 2e-4F) &&
                           std::fabs(pose.pitch) < 75.0F * kDegToRad;
            }
        }
        check(finiteInside,
              "all 520 sampled eye positions are finite and stay inside the M19 room box");
        check(outsidePlinth,
              "sampled eye path stays outside the central plinth footprint (ellipse > 1.2)");
        check(poseSafe,
              "all sampled look-at poses are finite, unit-forward and within 75 deg pitch");
        std::printf("  sampled path: minimum plinth-ellipse coordinate = %.3f\n", minimumEllipse);
    }

    std::printf("Tour route: invalid inputs and generic factory\n");
    {
        TourWaypoint a{"a", "A", {0, 1, 0}, {0, 1, -1}};
        TourWaypoint b{"b", "B", {1, 1, 0}, {1, 1, -1}};
        TourWaypoint c{"c", "C", {0, 1, 1}, {0, 1, 0}};
        check(makeClosedBezierRoute({a, b}).empty(), "fewer than three waypoints return an empty route");

        TourWaypoint bad = c;
        bad.eye.x = std::numeric_limits<float>::quiet_NaN();
        check(makeClosedBezierRoute({a, b, bad}).empty(),
              "a non-finite waypoint returns an empty route");
        TourWaypoint degenerate = c;
        degenerate.target = degenerate.eye;
        check(makeClosedBezierRoute({a, b, degenerate}).empty(),
              "a waypoint whose eye equals target is rejected");

        const TourRoute triangle = makeClosedBezierRoute({a, b, c});
        bool finiteHandles = true;
        for (const CubicBezierCurve &segment : triangle.eyeSegments)
        {
            finiteHandles = finiteHandles && finiteVec3(segment.p1) && finiteVec3(segment.p2);
        }
        check(triangle.stopCount() == 3 && triangle.segmentCount() == 3 && finiteHandles &&
                  nearVec3(triangle.eyeSegments[2].p3, a.eye, 1e-5F),
              "three valid points build a closed 3-stop/3-segment route with finite handles");
    }

    std::printf("Tour player: validation and start state\n");
    {
        TourPlayer player(gallery);
        check(player.valid() && near(player.settings().segmentSeconds, 5.0F) &&
                  near(player.settings().dwellSeconds, 1.5F),
              "default player over the gallery route is valid (5.0 s segment, 1.5 s dwell)");
        TourPlayer empty(makeClosedBezierRoute({}));
        check(!empty.valid() && !empty.start() && !empty.active(),
              "an empty route is invalid and cannot start");
        TourPlayer zeroSegment(gallery, TourPlayerSettings{0.0F, 1.0F});
        TourPlayer negativeDwell(gallery, TourPlayerSettings{1.0F, -0.1F});
        TourPlayer nanSegment(gallery, TourPlayerSettings{
                                           std::numeric_limits<float>::quiet_NaN(), 1.0F});
        TourPlayer zeroDwell(gallery, TourPlayerSettings{1.0F, 0.0F});
        check(!zeroSegment.valid() && !zeroSegment.start() && !negativeDwell.valid() &&
                  !negativeDwell.start() && !nanSegment.valid() && !nanSegment.start() &&
                  zeroDwell.valid() && zeroDwell.start(),
              "zero/NaN segment time and negative dwell are rejected; zero dwell is valid");

        check(player.start() && player.active() && !player.paused() &&
                  player.currentStop() == 0 && near(player.segmentProgress(), 0.0F) &&
                  near(player.dwellRemaining(), 1.5F) &&
                  samePose(player.pose(), gallery.stops[0].pose),
              "start begins active/unpaused at stop 1 with 1.5 s dwell and exact home pose");
        TourPlayerSettings fastSettings{1.0F, 0.0F};
        TourPlayer replay(gallery, fastSettings);
        replay.start();
        replay.update(none(), 0.25F);
        check(replay.start() && replay.currentStop() == 0 &&
                  near(replay.segmentProgress(), 0.0F) && near(replay.dwellRemaining(), 0.0F) &&
                  samePose(replay.pose(), gallery.stops[0].pose),
              "calling start again rewinds progress and pose to stop 1");
        replay.stop();
        check(!replay.active() && !replay.update(none(), 1.0F),
              "stop deactivates the player so later updates do nothing");
    }

    std::printf("Tour player: dwell, travel, arrival and looping\n");
    {
        TourPlayerSettings fastSettings{1.0F, 0.5F};
        TourPlayer player(gallery, fastSettings);
        player.start();
        check(!player.update(none(), 0.25F) && near(player.dwellRemaining(), 0.25F) &&
                  player.currentStop() == 0 && samePose(player.pose(), gallery.stops[0].pose),
              "dwell counts down without redraw or movement and keeps the exact stop pose");
        check(!player.update(none(), 0.25F) && near(player.dwellRemaining(), 0.0F) &&
                  near(player.segmentProgress(), 0.0F),
              "finishing dwell alone neither moves nor consumes travel time");
        check(player.update(none(), 0.25F) && near(player.segmentProgress(), 0.25F) &&
                  nearVec3(player.pose().eye, gallery.poseAt(0, 0.25F).eye, 1e-5F),
              "first travel tick sets progress 0.25 and follows segment 0 poseAt");
        check(player.update(none(), 0.25F) && near(player.segmentProgress(), 0.5F) &&
                  samePose(player.pose(), gallery.poseAt(0, 0.5F), 1e-4F),
              "second travel tick reaches progress 0.5 on the same Bezier segment");
        check(player.update(none(), 0.5F) && player.currentStop() == 1 &&
                  near(player.segmentProgress(), 0.0F) && near(player.dwellRemaining(), 0.5F) &&
                  samePose(player.pose(), gallery.stops[1].pose),
              "crossing progress 1 snaps to exact stop 2 and starts its dwell");
        check(!player.update(none(), 0.25F) && near(player.dwellRemaining(), 0.25F) &&
                  player.currentStop() == 1 && near(player.segmentProgress(), 0.0F),
              "stop 2 dwell freezes progress and pose for its full 0.5 s");
        check(!player.update(none(), 0.25F) && near(player.dwellRemaining(), 0.0F) &&
                  player.currentStop() == 1 && near(player.segmentProgress(), 0.0F),
              "finishing stop 2 dwell only clears the timer without moving");
        check(player.update(none(), 0.25F) && near(player.segmentProgress(), 0.25F) &&
                  nearVec3(player.pose().eye, gallery.poseAt(1, 0.25F).eye, 1e-5F),
              "after stop 2 dwell, travel advances along segment 1");

        TourPlayer pause(gallery, TourPlayerSettings{1.0F, 0.0F});
        pause.start();
        pause.update(none(), 0.1F);
        RoamInput toggle = none();
        toggle.tourPause = true;
        check(pause.update(toggle, 0.1F) && pause.paused() &&
                  near(pause.segmentProgress(), 0.1F),
              "Space toggles pause before integration and preserves progress 0.1");
        const CameraPose heldPose = pause.pose();
        check(!pause.update(none(), 0.5F) && near(pause.segmentProgress(), 0.1F) &&
                  samePose(pause.pose(), heldPose),
              "paused updates neither advance progress nor request redraw");
        check(pause.update(toggle, 0.1F) && !pause.paused() &&
                  near(pause.segmentProgress(), 0.2F),
              "second Space resumes from progress 0.1 and integrates the same tick");

        TourPlayer pauseDwell(gallery, TourPlayerSettings{1.0F, 1.0F});
        pauseDwell.start();
        pauseDwell.update(none(), 0.25F);
        pauseDwell.update(toggle, 0.5F);
        const float heldDwell = pauseDwell.dwellRemaining();
        check(pauseDwell.paused() && near(heldDwell, 0.75F) &&
                  !pauseDwell.update(none(), 0.5F) && near(pauseDwell.dwellRemaining(), 0.75F),
              "pause during dwell also freezes the dwell timer (0.75 s remains)");
        check(pauseDwell.update(toggle, 0.25F) && !pauseDwell.paused() &&
                  near(pauseDwell.dwellRemaining(), 0.5F),
              "resuming during dwell spends the tick continuing only the dwell countdown");

        TourPlayer dtGuard(gallery, TourPlayerSettings{1.0F, 0.0F});
        dtGuard.start();
        const bool zeroDt = dtGuard.update(none(), 0.0F);
        const bool negativeDt = dtGuard.update(none(), -0.5F);
        const bool nanDt = dtGuard.update(none(), std::numeric_limits<float>::quiet_NaN());
        check(!zeroDt && !negativeDt && !nanDt && near(dtGuard.segmentProgress(), 0.0F),
              "zero, negative and NaN dt neither integrate nor mark a redraw");

        TourPlayer clamped(gallery, TourPlayerSettings{1.0F, 0.0F});
        clamped.start();
        clamped.update(none(), 0.2F);
        clamped.update(none(), 5.0F);
        check(clamped.currentStop() == 1 && near(clamped.segmentProgress(), 0.0F),
              "oversized dt arrives at only the next stop instead of skipping stops");

        TourPlayer lap(gallery, TourPlayerSettings{1.0F, 0.0F});
        lap.start();
        bool loopOk = true;
        for (std::size_t i = 0; i < gallery.stopCount(); ++i)
        {
            const bool moved = lap.update(none(), 1.0F);
            const std::size_t expected = (i + 1) % gallery.stopCount();
            loopOk = loopOk && moved && lap.currentStop() == expected &&
                     near(lap.segmentProgress(), 0.0F) &&
                     samePose(lap.pose(), gallery.stops[expected].pose);
        }
        check(loopOk && lap.active() && !lap.paused(),
              "zero-dwell full lap visits stops 2..8 then closes exactly onto stop 1");
    }

    std::printf("Tour player: stop jumps, pause commands and reset\n");
    {
        TourPlayer player(gallery, TourPlayerSettings{1.0F, 0.0F});
        player.start();
        check(player.jumpToStop(4) && player.paused() && player.currentStop() == 4 &&
                  near(player.segmentProgress(), 0.0F) && near(player.dwellRemaining(), 0.0F) &&
                  samePose(player.pose(), gallery.stops[4].pose),
              "jumpToStop(4) writes exact stop 5 pose, clears progress and pauses");
        check(!player.jumpToStop(4), "jumping to the already-paused same stop is a no-op");
        check(!player.jumpToStop(99) && player.currentStop() == 4 &&
                  samePose(player.pose(), gallery.stops[4].pose),
              "out-of-range jump is rejected without changing state");
        check(player.nextStop() && player.currentStop() == 5 &&
                  samePose(player.pose(), gallery.stops[5].pose),
              "nextStop moves from stop 5 to exact stop 6");
        check(player.previousStop() && player.currentStop() == 4 &&
                  samePose(player.pose(), gallery.stops[4].pose),
              "previousStop moves from stop 6 back to exact stop 5");

        TourPlayer wrap(gallery, TourPlayerSettings{1.0F, 0.0F});
        wrap.start();
        check(wrap.previousStop() && wrap.currentStop() == 7 && wrap.paused() &&
                  samePose(wrap.pose(), gallery.stops[7].pose),
              "previousStop from stop 1 wraps to exact stop 8");

        RoamInput digit = none();
        digit.stopSlot = 2;
        wrap.jumpToStop(5);
        check(wrap.update(digit, 1.0F) && wrap.paused() && wrap.currentStop() == 2 &&
                  samePose(wrap.pose(), gallery.stops[2].pose),
              "pulse stopSlot=2 jumps to stop 3 and stays paused even with dt=1");
        RoamInput badDigit = none();
        badDigit.stopSlot = 8;
        check(!wrap.update(badDigit, 1.0F) && wrap.currentStop() == 2 &&
                  wrap.paused(),
              "stopSlot=8 is out of range and changes nothing");
        RoamInput next = none();
        next.tourNext = true;
        check(wrap.update(next, 0.0F) && wrap.currentStop() == 3 &&
                  wrap.paused() && wrap.update(next, 0.0F) &&
                  wrap.currentStop() == 4,
              "pulse tourNext advances one stop per pulse and remains paused");
        RoamInput previous = none();
        previous.tourPrevious = true;
        check(wrap.update(previous, 0.0F) && wrap.currentStop() == 3 &&
                  samePose(wrap.pose(), gallery.stops[3].pose),
              "pulse tourPrevious steps back one exact stop");

        TourPlayer travel(gallery, TourPlayerSettings{1.0F, 0.0F});
        travel.start();
        travel.update(none(), 0.2F);
        RoamInput reset = none();
        reset.reset = true;
        check(travel.update(reset, 0.1F) && travel.paused() &&
                  travel.currentStop() == 0 && near(travel.segmentProgress(), 0.0F) &&
                  near(travel.dwellRemaining(), 0.0F) &&
                  samePose(travel.pose(), gallery.stops[0].pose),
              "R during travel returns to exact stop 1, pauses and clears progress/dwell");
        check(!travel.update(reset, 0.1F) && travel.paused() &&
                  travel.currentStop() == 0 &&
                  samePose(travel.pose(), gallery.stops[0].pose),
              "holding R at the already reset stop requests no repeated redraw");
    }

    std::printf("Tour player: CameraController integration\n");
    {
        Camera camera = makeM18Camera();
        CameraController controller(camera);
        TourPlayer player(gallery, TourPlayerSettings{1.0F, 0.0F});
        player.start();
        controller.setPose(player.pose(), camera);
        check(samePose(controller.pose(), controller.home()) &&
                  near(camera.fovYRadians, 77.0F * kDegToRad, 1e-7F) &&
                  near(camera.aspect, 16.0F / 9.0F, 1e-6F) &&
                  nearVec3(camera.up, {0.0F, 1.0F, 0.0F}, 1e-6F),
              "applying tour start pose reproduces M19 home and leaves lens fields untouched");

        player.update(none(), 0.5F);
        controller.setPose(player.pose(), camera);
        const CameraPose &applied = controller.pose();
        const Vec3 expectedForward =
            CameraController::forwardFromAngles(player.pose().yaw, player.pose().pitch);
        check(samePose(applied, player.pose(), 2e-4F) &&
                  nearVec3(camera.target, player.pose().eye + expectedForward, 2e-4F) &&
                  poseLooksAt(player.pose(), gallery.targetAt(0, 0.5F)) &&
                  nearVec3(camera.up, {0.0F, 1.0F, 0.0F}, 1e-6F) &&
                  near(camera.fovYRadians, 77.0F * kDegToRad, 1e-7F),
              "setPose(mid-segment pose) preserves unit target direction, world up and lens");

        player.jumpToStop(4);
        controller.setPose(player.pose(), camera);
        RoamInput forward = none();
        forward.forward = true;
        const CameraPose tourPose = controller.pose();
        check(controller.update(forward, 0.5F, camera) &&
                  near(controller.pose().yaw, tourPose.yaw, 1e-5F) &&
                  near(controller.pose().pitch, tourPose.pitch, 1e-5F) &&
                  !nearVec3(controller.pose().eye, tourPose.eye, 1e-3F),
              "manual M19 movement can resume from a tour stop without turning the camera");
    }

    return g_failures;
}
