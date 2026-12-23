# Original deadzones: Steel Battalion and Line of Contact

These are the deadzones the original games apply to the Steel Battalion controller during a mission. The values were read from the original game code. They were not measured on a physical controller.

Checked versions: Steel Battalion (Europe), Steel Battalion (USA) and Line of Contact. The deadzone values are identical in all three.

## Summary

| Control | Deadzone | Reads as zero (raw value) | First value outside the deadzone |
|---|---|---|---|
| Rotation lever | 20% around center | -6400 to 6655 | -26 / +26 (of -128 to 127) |
| Sight change X | 20% around center | -6400 to 6655 | -26 / +26 (of -128 to 127) |
| Sight change Y | 20% around center | -6656 to 6399 | -26 / +26 (of -128 to 127) |
| Aiming lever X / Y | none | - | - |
| Left, middle, right pedal | about 16.4% of travel | 0 to 10751 | 26 (of 0 to 239) |
| Tuner dial | none (fixed positions) | - | - |
| Gear lever | none (fixed positions) | - | - |

Raw values are the 16-bit values from the controller report:

- Rotation lever and sight change stick: signed, -32768 to 32767, center 0
- Aiming lever: unsigned, 0 to 65535, center 32768
- Pedals: unsigned, 0 to 65535, released 0

## Constants

| Constant | Value | Used for |
|---|---|---|
| Stick and pedal threshold | 25.6 | 20% of 128 for sticks, 10% of 256 for pedals |
| Pedal offset | 4096 | subtracted from the raw pedal value (16 x 256) |
| Pedal scale | 1/256 | 16-bit to 8-bit |

## Rotation lever and sight change stick

The game only uses the upper 8 bits of each axis, as a signed value.

```
rotation = signed8(raw >> 8)
sight_x  = signed8(raw >> 8)
sight_y  = signed8((0xFFFF - raw) >> 8)     // inverted, raw taken as unsigned 16-bit

if abs(value) < 25.6:
    value = 0
```

- Values from -25 to 25 become 0. Values of 26 and above, or -26 and below, pass through unchanged.
- **Each axis is checked on its own.** The sight change deadzone is a square, not a circle.
- **There is no rescaling.** The output jumps from 0 straight to 26, about 20% of full deflection.
- Because sight Y is inverted this way, a raw value of 0 reads as -1, not 0. The deadzone hides this during a mission. It is also why the raw limits for Y are shifted compared to X.

## Pedals

All three pedals are handled the same way, in two steps.

```
// step 1: offset
value = raw > 4096 ? raw - 4096 : 0
value = trunc(value / 256)

// step 2: threshold
if value < 25.6:
    value = 0
```

- Step 1 alone removes 6.25% of the travel. Together with step 2, the pedal starts to respond at raw 10752. That is 42 on a 0 to 255 scale.
- **There is no rescaling here either.** The first value is 26 and a fully pressed pedal gives 239, not 255.

## Aiming lever

The aiming lever has no spring and stays where you leave it. The game treats it as an absolute position, so there is no deadzone. It only applies the center and range from its own calibration.

```
pos   = trunc((32767 - raw) / 256)
aim_x = clamp(trunc((center_x - pos) * 128 / range_x), -128, 127)
aim_y = clamp(trunc((pos - center_y) * 128 / range_y), -128, 127)
```

## Tuner dial and gear lever

Both report fixed positions, so the raw position is used directly. No deadzone affects the result.

## Exception: replay camera in Line of Contact

The Line of Contact replay viewer reads the sight change stick live, without the deadzone. Any small offset at rest slowly turns the replay camera.

## Code locations

Virtual addresses in the original executables:

| | Steel Battalion (Europe) | Steel Battalion (USA) | Line of Contact |
|---|---|---|---|
| Stick deadzone check | `0x4A3E8` | `0x4A6D8` | `0x1B0DC` |
| Pedal offset | `0x4A19E` | `0x4A48E` | `0x1AF85` |
| Pedal threshold check | `0x4A4F8` | `0x4A7E8` | `0x1B111` |
| Constant 25.6 (float) | `0x260FA0` | `0x2616E0` | `0x1ECD60` |
| Constant 4096 (float) | `0x260FA4` | `0x2616E4` | `0x1ECD58` |

## In Steelbound

Steelbound runs the original game code, so these deadzones are always active. Deadzones set in the launcher are applied before them.
