# Camera stabilization in Classic

Fallout 3 and New Vegas share the top-down camera code. Watch a stationary
landmark to narrow down a flicker. If the whole scene shifts vertically, check
height tracking. If parallel lines suddenly converge, check the projection.
If the landmark stays still while a wall or roof flashes, check visibility.

## Porting the height filter to another project

This standalone C++11 adaptation uses Classic's defaults. Keep one instance
per camera across frames. Pass elapsed **milliseconds** since its last update
from a monotonic clock. In a Y-up engine, pass the player's Y coordinate.
Scale the 300-unit threshold and 90-unit aim offset to your world units.
See the repository's [MIT license](LICENSE) for the notice to retain when
copying code.

```cpp
#include <cmath>

struct CameraHeight {
    float height = 0.0f;
    bool initialized = false;

    float update(float playerHeight, unsigned elapsedMs) {
        const float gap = playerHeight - height;
        if (!initialized || std::fabs(gap) > 300.0f || elapsedMs >= 250) {
            height = playerHeight;
            initialized = true;
        } else {
            height += gap * (elapsedMs / 250.0f);
        }
        return height;
    }
};
```

1. After the engine's normal camera logic, compute the focus point as
   `(player.x, player.y, tracker.update(player.z, elapsedMs) + 90)` for Z-up.
   For an explicit camera cut, reset `tracker = CameraHeight{};` first.
2. Set `position = focus - forward * distance` using the unit vector pointing
   into the scene. Apply the matching orientation and orthographic projection
   before the engine updates world transforms and culls visible objects.
3. Check whether the engine rewrites the projection later in the frame.
   If so, reapply the same bounds there for the gameplay camera only. The
   height filter alone cannot prevent a switch to perspective.

## Keeping the view steady

The engine writes its own camera position and rotation before it updates the
camera node. Classic redirects that update to `CameraNodeUpdateHook` in
[main.cpp](plugin/src/main.cpp). The hook writes the top-down pose **after**
the engine's writes and **before** calling the original node update. This lets
the child camera inherit the final pose in the same update.

Classic builds the viewing direction from the selected yaw and pitch. The
camera sits back along that direction from a point 90 game units above the
tracked height. The target follows the player's X and Y immediately. Only
the height (`followZ`) eases over steps and rubble.

Each update closes a fraction of the remaining height difference equal to
`min(1, elapsed_ms / 250)`. At 16 ms that closes 6.4% of the gap. The 250 ms
value controls the response rate, so a sequence of short frames can take
longer than 250 ms to settle. Classic takes the player's height immediately
on the first update, after a gap of at least 250 ms, or when the height
difference exceeds 300 units. A large elevation change through a door
therefore doesn't leave the camera catching up from the previous floor.

The ceiling cut and ghost floor use the player's actual Z so they stay aligned
with the player while the view catches up. Zoom has its own smoothing.
[`SmoothZoom`](plugin/src/zoom.h) eases the width multiplier toward its target
at an exponential rate of 12 per second and snaps within 0.0005 of the target.

## Keeping the projection consistent

Classic sets the world camera's viewing volume (frustum) in two places in
[main.cpp](plugin/src/main.cpp). **Keep both paths in sync.**

- `SetViewFrustumHook` substitutes the orthographic projection when the engine
  sets the world camera's frustum during top-down play.
- `CameraNodeUpdateHook` also writes the frustum directly on camera updates
  with a valid width, camera and client rectangle. The engine can skip its
  setter. In Craterside Supply, relying on the setter alone left the view
  in perspective.

Both paths request half-width equal to half the zoomed width, half-height
equal to half-width times [client height divided by width](plugin/src/screen.cpp),
near distance 10, far distance four times the camera distance, and the
orthographic flag. The setter also applies the engine's near-plane limits.

Talking-head close-ups deliberately use [perspective](plugin/src/talk.cpp).
The face editor bypasses the top-down override. `IsoOn` saves the original
frustum and `IsoOff` restores it when available, since the engine may also
skip the setter on the way out.

## Keeping walls and roofs from flashing

Classic checks for obstructions when more than 100 ms have elapsed since the
last check and the player has a cell. It updates fades every top-down camera
update. Two details in [ray.cpp](plugin/src/ray.cpp) prevent rapid reversals.

- `OccludersFrame` keeps targeting the ghost fade for 400 ms after the last
  hit. A single missed check at a wall edge won't start bringing the wall back.
- `PickDrawn` includes objects already switched off. Otherwise, hiding an
  object could make the next check miss it, bring it back, and hide it again.

In outdoor areas that support roof cutting, `RoofTick` in
[main.cpp](plugin/src/main.cpp) waits for three consecutive overhead checks
that disagree with the current state before toggling the cut. This filters
out brief crossings under beams.

## In-game regression checks

| Action | Expected result |
| --- | --- |
| Walk up stairs, then change floors through a door with a large elevation change. | The view eases over steps and catches up immediately on the large change. |
| Enter an interior, zoom, open a talking-head conversation, then exit it. | Parallel edges stay parallel during zoom. Perspective appears for the close-up and clears on return. |
| Inch back and forth along a wall edge, then move clear. | The wall stays faded through short misses and returns gradually once clear. |
| Cross a narrow beam, then stand under a low roof in the main wasteland. | A brief crossing leaves the cut unchanged. Sustained cover activates it. |
