# Anthropometry and the kinematic walking model

This page says what the 0.2 kinematic backend assumes, where those assumptions come from, and,
just as important, **what has not been verified**.

## Body proportions: unverified

Segment lengths come from fixed fractions of body height `H`, collected in one struct
(`Proportions` in `core/include/locomora/skeleton.hpp`):

| Quantity | Fraction of H |
|---|---|
| Hip joint centre height | 0.530 |
| Knee joint centre height | 0.285 |
| Ankle joint centre height | 0.039 |
| Hip centre to shoulder line (trunk) | 0.288 |
| Neck joint to top of head | 0.130 |
| Foot length (heel to toe) | 0.152 (ankle 25 % of the length from the heel) |
| Distance between the hip joint centres | 0.100 |

These are in the style of the widely used Drillis & Contini / Winter tables, and are written from
memory of those tables. **They have not been checked against the primary sources.** Treat them as
plausible adult values, not as a reference. Someone with access to the original tables should
review them (a good first contribution; see [CONTRIBUTING.md](../CONTRIBUTING.md)). Body
randomization, mass and BMI arrive in 0.6.

## Conventions

- World frame: x forward, y left, z up, gravity along -z.
- Segment frames: z along the segment toward the proximal joint, x anterior, origin at the
  proximal joint (feet: at the ankle). The pelvis and trunk share the hip-centre origin.
- Quaternions use the Hamilton convention. A sensor at rest reads +g along "up".

## How a walk is generated

The backend does **not** replay recorded data and does **not** simulate physics. It plans where
the feet go and solves the legs around that:

1. **Pelvis path.** Forward speed is the requested mean with a small twice-per-stride ripple;
   height dips in double support and peaks in mid-stance; lateral sway, pelvis yaw/roll/pitch and
   trunk yaw/roll/pitch are low-order harmonics of the stride phase. Stride timing wobbles
   smoothly (sum of slow sinusoids, scaled by `stride_time_cv`).
2. **Foot placement.** Each heel strikes ahead of the pelvis by a fixed fraction of the stance
   distance. A stance foot is planted in the world and rolls heel, flat, toe. A swing foot follows
   a cubic Hermite arc between toe-off and the next heel strike plus a clearance bump.
3. **Legs.** Two-bone inverse kinematics puts the knee in front of the hip-ankle line. The
   fraction of frames where a target was out of reach is reported as `ik_clamped_fraction`.
4. **Impairments** are controlled perturbations of the above: step-time and step-length
   asymmetry, leg-length difference, reduced swing clearance per side.

Foot-pitch and trunk/pelvis amplitudes are hand-built shapes in the style of textbook normative
curves. **They were not fitted to measured data.**

## Measured behaviour of the default walk (1.75 m, 1.3 m/s)

From the unit tests and the diagnostics written with every walk:

| Quantity | Value | Comment |
|---|---|---|
| Mean speed | within 0.1 % of request | |
| Stance-foot slip | < 1 mm/s | feet are planted by construction |
| Swing clearance | about 2.4 cm | |
| Pelvis vertical range | about 7 cm | **higher than typical reports** (a few cm) |
| Knee flexion range | about 4 to 76 degrees | peak is on the high side of typical values |
| Peak hip flexion | about 45 degrees | **higher than typical values** (around 30) |
| IK clamped fraction | 0 % | frames where the ankle target was missed by more than 2 mm |

## Known limits

- The vertical range of the pelvis, peak knee flexion and peak hip flexion exceed typical values.
  Vertical range also grows quickly with speed (about 11 cm at 1.9 m/s). As a consequence the
  vertical trunk acceleration of the default walk is about +-5 m/s^2, larger than typical
  measurements (roughly half that).
- Legs miss their target by more than 2 mm in a few percent of frames for fast walking
  (3 % at 1.6 m/s, 6 % at 1.9 m/s), short subjects at 1.3 m/s (4 % at 1.55 m), strong step-length
  asymmetry (2 %) and a 3 cm leg-length difference (3 %, with a pelvis range of about 10 cm).
  Targets are pulled back to the reachable point, so the output stays valid; the fraction is
  reported as `ik_clamped_fraction` in every walk's metadata.
- Arms, head dynamics and soft-tissue motion are absent; the head is rigid with the trunk.
- No ground-reaction forces, no foot-strike impact transients. Real IMUs on the trunk see
  heel-strike shocks that this model does not produce.
- A single parametric gait, not a population: all variability comes from the knobs in the config.
- Conclusions about real patients cannot be drawn from this model. See
  [VALIDATION.md](VALIDATION.md).
