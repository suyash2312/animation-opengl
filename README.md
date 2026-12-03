# Smart City Traffic Simulation

A real-time 3D urban traffic simulation built with **C++23** and **OpenGL 3.3**. The project models a four-way intersection with animated vehicles, traffic signals, pedestrians, street infrastructure, day/night lighting, and shadow mapping.

## Features

- Four-direction vehicle traffic with queue handling, vehicle spacing, and turning/U-turn movement.
- Adaptive traffic-signal timing based on waiting-vehicle demand.
- Pedestrian crossing phases, animated pedestrians, and pedestrian signals.
- Vehicle models loaded through Assimp (including sedan, SUV, taxi, and ambulance models).
- Day/night mode, illuminated windows, streetlights, and vehicle headlights.
- Directional shadow mapping for daytime and point-light shadow cubemaps for streetlights at night.
- Camera orbit, pan, and zoom controls.
- HUD with simulation and traffic information.
- Adjustable vehicle speed and traffic density.

## Technology stack

| Technology        | Purpose                                       |
| ----------------- | --------------------------------------------- |
| C++23             | Application and simulation code               |
| OpenGL 3.3        | Real-time graphics                            |
| GLFW 3.3+         | Window, input, and OpenGL context             |
| GLAD              | OpenGL function loading                       |
| GLM               | Vector and matrix mathematics                 |
| Assimp            | Importing 3D vehicle models                   |
| FreeType          | HUD text rendering                            |
| CMake 3.20+       | Build configuration                           |
| MinGW-w64 / MSYS2 | Compiler toolchain used for the Windows build |

## Project structure

```text
SmartCityTrafficShadow/
├── CMakeLists.txt
├── assets/
│   ├── fonts/                 # Optional bundled HUD font
│   └── models/cars/           # Vehicle models and textures
├── external/
│   └── glad/                  # GLAD source and headers
├── shaders/                   # Main, vehicle, and shadow shaders
└── src/
    ├── application/           # GLFW window and OpenGL context lifecycle
    ├── assets/                # Vehicle asset loading/ownership
    ├── camera/                # Camera orbit, pan, and zoom
    ├── input/                 # Keyboard controls
    ├── rendering/             # Scene, meshes, lighting, and shadows
    ├── traffic/               # Vehicle movement, spawning, and signals
    ├── ui/                    # HUD
    ├── VehicleModel.cpp/.h    # Imported model rendering
    └── main.cpp               # Application orchestration and frame loop
```

### Module responsibilities

- **Application:** initializes GLFW, creates the OpenGL context, loads GLAD, and manages window lifecycle.
- **Camera:** calculates view/projection matrices and handles mouse-based camera movement.
- **InputController:** handles day/night, speed, and density keyboard controls.
- **TrafficSimulation:** updates vehicle queues, movement, turning vehicles, and intersection occupancy.
- **TrafficSignal:** manages signal phases and demand-based green durations.
- **TrafficSpawner:** adds vehicles according to the selected density.
- **VehicleAssets / VehicleModel:** loads and renders imported vehicle models.
- **PrimitiveMesh / Renderer:** manages primitive geometry and common scene drawing.
- **StaticScene:** draws the fixed road network, sidewalks, buildings, trees, and streetlights.
- **PedestrianRenderer:** draws pedestrian models and crossing signals.
- **ShadowRenderer:** creates and renders directional and point-light shadow maps.
- **HUD:** renders the on-screen simulation information.

`main.cpp` coordinates these modules and owns the main application loop.

## Requirements

Install the following development packages and make them discoverable by CMake:

- OpenGL development libraries
- GLFW 3.3 or newer
- GLM
- Assimp
- FreeType
- A C++23-capable compiler
- CMake 3.20 or newer
- The GLAD source already included under `external/glad/`

On Windows, this project has been configured for the MSYS2 **UCRT64** environment. Install the corresponding UCRT64 packages for GLFW, GLM, Assimp, FreeType, and the compiler before configuring the project.

## Build on Windows (PowerShell)

Open PowerShell in the project root directory.

Configure:

```powershell
cmake -S . -B build -G "MinGW Makefiles" -DCMAKE_PREFIX_PATH="C:/msys64/ucrt64" -DCMAKE_BUILD_TYPE=Release
```

Build:

```powershell
cmake --build build --parallel
```

Run:

```powershell
.\build\SmartCityTraffic.exe
```

The CMake post-build step copies the `shaders/` directory beside the main executable. Keep the `assets/` directory available at the location expected by the asset-path resolver; the vehicle models and any required textures must not be omitted when sharing or moving the project.

### Other generators and operating systems

The same CMake project can be configured with another supported compiler and generator, provided the required dependencies are installed and discoverable. For example, on a system using the default CMake generator:

```bash
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --parallel
```

The Windows UCRT64 prefix above is specific to the stated MSYS2 setup and should not be copied unchanged to other systems.

## Controls

| Input                            | Action                       |
| -------------------------------- | ---------------------------- |
| `N`                              | Toggle day/night mode        |
| `+` or keypad `+`                | Increase vehicle speed       |
| `-` or keypad `-`                | Decrease vehicle speed       |
| `1`–`5`                          | Select traffic density level |
| Mouse wheel                      | Zoom camera in/out           |
| Hold left mouse button and drag  | Rotate camera                |
| Hold right mouse button and drag | Pan camera                   |

Speed changes are applied in increments of 0.2 and are clamped between 1.0 and 5.0. The input controller starts at speed 2.6. Density selection enables density-controlled spawning.

## Assets and fonts

Vehicle models are stored under:

```text
assets/models/cars/Models/GLB format/
```

The project uses the GLB vehicle assets in this directory. Keep the original model files and any associated textures together.

For the HUD, the application first looks for:

```text
assets/fonts/DejaVuSans.ttf
```

If that file is not present, the HUD implementation tries several system font locations. To make the project portable across machines, include a font file at the path above. Respect the font's licence when redistributing it.

## Build targets

CMake defines three executables:

- `SmartCityTraffic` — the main traffic simulation.
- `ModelInspector` — a utility for inspecting imported model information.
- `ModelViewer` — a utility for viewing imported models.

The default build builds all configured targets.

## Troubleshooting

**CMake cannot find a dependency**

Confirm that the dependency's development package is installed in the same environment as the compiler, and that `CMAKE_PREFIX_PATH` points to the correct package prefix.

**The executable starts but cannot find a shader**

Run the executable from the project root, or ensure the `shaders/` directory copied by the post-build step is beside the executable.

**Vehicle models fail to load**

Check that the `assets/models/cars/Models/GLB format/` directory and the required GLB files are present. Also verify that the program's asset path resolution points to the project assets directory.

**HUD text is missing**

Place `DejaVuSans.ttf` in `assets/fonts/`, or install a font at one of the system locations checked by `HUD.cpp`.

**The window opens but the scene is black or incomplete**

Check the console output for shader compilation errors, missing assets, or failed OpenGL resource initialization. Confirm that the graphics driver supports OpenGL 3.3 or newer.

## Development notes

- Keep generated directories such as `build/` and `build_old/` out of source control.
- Do not remove the `assets/`, `shaders/`, or `external/glad/` directories when distributing the project.
- If source files are added or removed, update the executable's source list in `CMakeLists.txt`.
- Test both day and night rendering after modifying lighting or shadow code.
- Test traffic signal transitions and pedestrian crossings after modifying simulation timing.

## Credits and licences

The vehicle models are from the Kenney car asset collection included in the project. Retain the original asset licence/credit information when redistributing those assets. Third-party libraries and fonts remain subject to their respective licences.
