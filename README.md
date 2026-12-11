# Kheiron

**Kheiron** is a 6-axis desktop robot arm by Orbinel Robotics, designed to be 3D printed and built with off-the-shelf servos, for schools and makers.

- 6 joints with a spherical wrist, plus a gripper
- Feetech STS3215 serial bus servos, ESP32 controller
- Runs programs on its own from a `.orb` file; a tablet web app starts and stops them
- Hardware emergency stop wired to the controller

> **Status: first prototype.** The design works in simulation and is being printed and assembled. Not ready for production use.

| Folder | What it is | License |
|---|---|---|
| `hardware/` | Fusion source files, STL parts, URDF model and multibody data | CERN-OHL-S v2 |
| `firmware/` | ESP32 firmware (`kheiron/`), `.orb` reader tests and a simulated robot (`kheiron_test/`), older bridge and test sketches | MIT |
| `docs/` | Controller and `.orb` format spec, wiring, tool interface | MIT |

Try it in the browser first: [Orbinel Motion](https://orbinel.it/motion/). The simulator, the Studio editor and the tool generator live in [orbinel-software](https://github.com/Orbinel-Robotics/orbinel-software); AI, vision and voice in [orbinel-ai](https://github.com/Orbinel-Robotics/orbinel-ai).

## Before you power it on
- **Change the Wi-Fi password** in `firmware/kheiron/config.h` (`PASSWORD_WIFI`). Every robot must have its own.
- Wire the emergency stop before connecting the servos. The STOP button in the tablet app travels over Wi-Fi and is **not** an emergency stop.
- Keep hands away from the arm while it moves. Use it under adult supervision in schools.

## Firmware tests on a computer

```sh
cd firmware/kheiron_test
c++ -std=c++17 -I../kheiron test_orb.cpp -o test_orb && ./test_orb
python3 -I finto_robot.py   # simulated robot for the tablet web app
```

## Contributing
Contributions are welcome. Read [CONTRIBUTING.md](CONTRIBUTING.md) first. Security problems: see [SECURITY.md](SECURITY.md).

## License
Hardware: [CERN-OHL-S v2](hardware/LICENSE). Firmware and docs: [MIT](firmware/LICENSE). The names **Orbinel** and **Kheiron** and the Orbinel logo are not covered by these licenses.

---

**In italiano:** Kheiron è il braccio robotico a 6 assi di Orbinel, stampabile in 3D. Qui ci sono i file Fusion, gli STL, il modello URDF, il firmware ESP32 e la documentazione. Hardware con licenza CERN-OHL-S v2, firmware e documenti MIT. Prima di accenderlo cambia la password del Wi-Fi in `config.h`.
