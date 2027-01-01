# Iris gameplay model

`Iris-gameplay.glb` is the playable version of
[`Depth/Iris-depth.glb`](../NPC-2.8-20261229/Depth/Iris-depth.glb). It adds two eye
joints and twenty-one in-place clips. Meshes, morph targets, materials, rest pose and
joints 0 to 61 are unchanged, and the original 292-frame clip keeps its name,
`Iris | 3D controls`. The source file is never written.

| File | Content |
| --- | --- |
| `Iris-gameplay.glb` | 64 joints, 16 skinned meshes, 21 morph weights, 22 clips |
| `Iris-gameplay.json` | Eye limits, wave mask, clip lengths, speeds and foot contacts |
| `reference/Iris-depth.reference.json` | How Blender deforms the original file |
| `preview/` | Contact sheets rendered in Blender |

Axes are +Y up, +Z forward and +X toward her left, in metres.

## Eyes

`eye.L` (62) and `eye.R` (63) are children of `head`. Their rest rotation is the
identity, and the control rotation is `Ry(yaw) * Rx(pitch)`: positive yaw looks
to her left, positive pitch looks down.

The irises are painted layers on a curved sclera, so each joint sits at the
centre of that curve, deep in the head. A small turn slides the iris across the
eye. Map the gaze to the joint with the ranges in the JSON:

| Axis | Gaze | Joint |
| --- | --- | --- |
| Yaw | -30 to 30 degrees | -5.5 to 5.5 degrees |
| Pitch | -20 to 6 degrees | -2.5 to 0.8 degrees |

The gaze ranges are a visual estimate and can be tuned. The joint ranges are the
limit: looking further down pushes the iris over the lower lid. For a lower
gaze, tilt the head or add the original `LookDown` morphs, which reshape the
iris at the lid. Keep the `Look*` morphs at zero otherwise, because they add to
the joints. `Blink.L` and `Blink.R` work as before; bring the eye joints back
toward zero as a lid closes.

## Clips

| Clip | Seconds | Speed | Notes |
| --- | --- | --- | --- |
| `Idle` | 4 | 0 | Loop |
| `Walk` | 0.8 | 1.6 m/s | Loop, forward |
| `Run` | 0.6 | 4.0 m/s | Loop, forward |
| `WalkBack` | 0.733 | 1.6 m/s | Loop |
| `StrafeLeft`, `StrafeRight` | 0.733 | 1.6 m/s | Loop. Hips turn, face stays forward |
| `RunBack` | 0.6 | 4.0 m/s | Loop |
| `RunStrafeLeft`, `RunStrafeRight` | 0.6 | 4.0 m/s | Loop. Hips turn, face stays forward |
| `Wave` | 2.4 | - | Once, right arm. Use the `wave` mask |
| `SitIdle` | 4 | 0 | Loop. Seat top at `seatHeightMeters` |
| `SitDown`, `StandUp` | 1.4, 1.3 | 0 | Once. Feet stay planted |
| `TurnLeft20`, `TurnRight20` | 0.867 | 0 | Once, two steps |
| `TurnLeft45`, `TurnRight45` | 1.0 | 0 | Once, two steps |
| `TurnLeft90`, `TurnRight90` | 1.367 | 0 | Once, three steps |
| `TurnLeft180`, `TurnRight180` | 2.233 | 0 | Once, five steps |

- The root never moves. Speeds match `CdcView::Walk`. Scale playback by actual
  speed divided by clip speed to keep the feet planted.
- Every gait starts on left-foot contact. Blend gaits at the same phase.
- Loops write the rotation of all 62 original joints and the pelvis translation.
  They never write the eyes, morph weights or scale, so gaze and expression
  belong to the game.
- `Wave` starts and ends on the first frame of `Idle` and writes only the masked
  joints. The mask gives the spine and chest 0.35 so the gait still shows.
- `SitDown`, `SitIdle` and `StandUp` keep the root at the seat, 0.36 m behind the
  standing root. Move the root there on the first frame of `SitDown` and back on
  the last frame of `StandUp`. Cut to and from `Idle` at time 0 without a fade:
  the world pose is the same on both sides.
- Turns start and end in `Idle` at time 0. The game rotates the root by
  `rootYawDegrees`, sampled evenly over the clip and positive to her right, so
  the model turns by `Ry(-yaw)`. Any other root rotation slides the feet.
- In turns, `contactPhases` lists several intervals per foot. Gaits keep a single
  `[start, end]` pair, which can wrap past 1.
- Channels are `LINEAR` where a joint moves and `STEP` where it holds.

## Limits

- Hands rest just above the thighs in `SitIdle`. Seat backs can cross the tail.
- Clips were checked on contact sheets and by the tests, not in the engine.

Rebuild and test with the [Iris tools](../../../tools/iris/README.md).
