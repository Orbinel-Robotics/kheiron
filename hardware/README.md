# hardware

Copyright 2026 Christian Giancola (Orbinel Robotics).

This source describes Open Hardware and is licensed under the CERN-OHL-S v2.

You may redistribute and modify this source and make products using it under the terms of the CERN-OHL-S v2 (https://ohwr.org/cern_ohl_s_v2.txt).

This source is distributed WITHOUT ANY EXPRESS OR IMPLIED WARRANTY, INCLUDING OF MERCHANTABILITY, SATISFACTORY QUALITY AND FITNESS FOR A PARTICULAR PURPOSE. Please see the CERN-OHL-S v2 for applicable conditions.

Source location: https://github.com/Orbinel-Robotics/kheiron

As per CERN-OHL-S v2 section 4, should you produce hardware based on this source, you must where practicable maintain the Source Location visible on the external case of the robot or other products you make using this source.

## Contents

| Folder | What it is |
|---|---|
| `cad/` | Fusion source file of the whole arm: `braccio.f3d` |
| `stl/` | Printable parts, in millimetres: arm and two-finger gripper. The servos (Feetech STS3215) and the emergency stop button, with its own enclosure, are bought, not printed |
| `urdf/` | `kheiron.urdf` and the multibody data (masses, centres of mass, inertias), with `genera.py` to regenerate them |

STEP exports will be added for people who don't use Fusion.

**Status:** the arm is being printed and assembled for the first time. Expect changes.
