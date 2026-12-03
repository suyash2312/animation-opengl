# Smart Urban Mobility Simulator

A real-time 3D traffic simulation built using **C++23 and OpenGL 3.3**. The simulator models a four-way urban intersection with animated vehicles, pedestrians, adaptive traffic signals, and a detailed city environment.

The project brings together traffic simulation, 3D model loading, real-time rendering, shadow mapping, and dynamic lighting in a single interactive application.

## Screenshots


### Main Overview
<p align="center">
  <img src="screenshots/main-overview.png" width="85%" alt="Main overview of the Smart Urban Mobility Simulator">
</p>

### Simulation Views
<table>
  <tr>
    <td align="center">
      <img src="screenshots/simulation-1.png" width="100%" alt="Traffic simulation view 1">
    </td>
    <td align="center">
      <img src="screenshots/simulation-2.png" width="100%" alt="Traffic simulation view 2">
    </td>
  </tr>
  <tr>
    <td align="center">
      <img src="screenshots/simulation-3.png" width="100%" alt="Traffic simulation view 3">
    </td>
    <td align="center">
      <img src="screenshots/simulation-4.png" width="100%" alt="Traffic simulation view 4">
    </td>
  </tr>
</table>
<!-- Add screenshots of the simulator here -->

<!--
![Day Mode](screenshots/day-mode.png)
![Night Mode](screenshots/night-mode.png)
![Traffic Simulation](screenshots/traffic-simulation.png)
-->

## Features

### 1. Traffic Simulation

- Four-way intersection supporting traffic movement from all four directions.
- Lane-based vehicle movement and vehicle occupancy checks.
- Dynamic vehicle spawning with adjustable traffic density.
- Multiple vehicle models, including sedans, SUVs, taxis, and ambulances.
- Straight movement and U-turns using curved trajectories.
- Vehicle queues and intersection-clearance checks.
- Tracking of completed vehicles and traffic waiting times.

### 2. Adaptive Traffic Signals

- Signal timing based on traffic demand from horizontal and vertical directions.
- Queue-aware signal management.
- Separate green, yellow, and all-red phases.
- Dedicated pedestrian walk and clearance phases.
- Signal transitions managed by the traffic simulation.

### 3. Pedestrian Simulation

- Animated pedestrians in the urban environment.
- Dedicated pedestrian crossing areas.
- Zebra crossings and pedestrian pathways.
- Pedestrian movement coordinated with traffic signal phases.

### 4. 3D City Environment

- Four-way roads with lane markings and stop lines.
- Sidewalks, curbs, and zebra crossings.
- Buildings with windows and doors.
- Trees and other city elements.
- Imported 3D vehicle models using Assimp.

### 5. Real-Time Rendering and Lighting

- OpenGL-based 3D rendering with GLSL shaders.
- Directional shadow mapping for daytime scenes.
- Cubemap-based point-light shadow mapping for nighttime scenes.
- Dynamic day/night switching.
- Streetlights and vehicle headlights.
- Illuminated building windows during nighttime.
- Lighting and shadow calculations integrated into the rendering pipeline.

### 6. Interactive Camera and Controls

- Camera rotation, panning, and zoom.
- Adjustable vehicle speed.
- Five traffic-density settings.
- Day/night mode switching.
- On-screen HUD displaying simulation and performance information.

## HUD and Traffic Analytics

The application includes a custom HUD that displays live information about the simulation.

| Metric | Description |
|---|---|
| FPS | Current rendering frame rate |
| Signal phase | Active traffic signal phase |
| Time remaining | Time left in the current phase |
| Vehicle count | Number of vehicles currently in the simulation |
| Horizontal queue | Waiting vehicles on the horizontal axis |
| Vertical queue | Waiting vehicles on the vertical axis |
| Completed vehicles | Total vehicles that have completed their journey |
| Average waiting time | Average waiting time of completed vehicles |
| Queue delay | Accumulated vehicle queue delay |
| Speed | Current vehicle speed setting |
| Density | Selected traffic density level |

## Controls

| Input | Action |
|---|---|
| `N` | Toggle day/night mode |
| `1` – `5` | Change traffic density |
| `+` / `-` | Increase/decrease vehicle speed |
| Left mouse drag | Rotate camera |
| Right mouse drag | Pan camera |
| Mouse wheel | Zoom in/out |

## Technology Stack

| Technology | Usage |
|---|---|
| C++23 | Core application and simulation logic |
| OpenGL 3.3 | 3D graphics rendering |
| GLSL | Vertex and fragment shaders |
| GLFW | Window and input management |
| GLAD | OpenGL function loading |
| GLM | Vector and matrix mathematics |
| Assimp | Importing 3D vehicle models |
| FreeType | HUD text rendering |
| CMake | Project configuration and build system |

## Project Architecture

The project uses a modular C++ structure, with different components responsible for application management, rendering, traffic simulation, camera handling, and input processing.

```text
SmartUrbanMobilitySimulator/
│
├── assets/
│   ├── models/
│   │   └── cars/
│   └── fonts/
│
├── external/
│   └── glad/
│
├── shaders/
│
├── src/
│   ├── application/
│   │
│   ├── camera/
│   │
│   ├── input/
│   │
│   ├── rendering/
│   │   ├── Renderer
│   │   ├── ShadowRenderer
│   │   ├── PrimitiveMesh
│   │   ├── PedestrianRenderer
│   │   └── StaticScene
│   │
│   ├── traffic/
│   │   ├── TrafficSimulation
│   │   ├── TrafficSignal
│   │   └── TrafficSpawner
│   │
│   ├── ui/
│   │   └── HUD
│   │
│   ├── models/
│   │   └── VehicleModel
│   │
│   ├── utils/
│   │
│   ├── main.cpp
│   └── ...
│
├── CMakeLists.txt
└── README.md
```

Each module has its own responsibility, making the application easier to understand, maintain, and extend.

## Building and Running

### Requirements

- Windows or Linux
- C++23-compatible compiler
- CMake
- OpenGL 3.3 or higher
- GLFW
- GLM
- Assimp
- FreeType
- GLAD (included in the repository)

The project was built and tested on Windows using **MSYS2 UCRT64 and MinGW**.

### 1. Clone the Repository

```bash
git clone https://github.com/suyash2312/smart-urban-mobility-simulator.git
cd smart-urban-mobility-simulator
```

### 2. Configure the Project

For Windows with MSYS2 UCRT64:

```powershell
cmake -S . -B build -G "MinGW Makefiles" -DCMAKE_PREFIX_PATH="C:/msys64/ucrt64" -DCMAKE_BUILD_TYPE=Release
```

### 3. Build

```powershell
cmake --build build --parallel
```

### 4. Run

```powershell
.\build\SmartCityTraffic.exe
```

Make sure the required runtime DLLs are available when launching the executable.

## Implementation Details

A few of the more involved parts of the project are:

**Vehicle movement:** Vehicles follow lane-based paths and check intersection occupancy before proceeding. Turning vehicles use curved trajectories to navigate the intersection.

**Traffic management:** Traffic demand is tracked along the two main intersection axes. Signal phases control vehicle movement and provide dedicated time for pedestrian crossings.

**Shadow mapping:** The rendering system uses a directional shadow map for daytime lighting and cubemap-based shadow maps for point lights at night.

**3D model loading:** Assimp is used to load vehicle models and their mesh data into OpenGL rendering resources.

**Modular design:** Rendering, traffic simulation, camera control, input, HUD, and application lifecycle are separated into independent modules.

## Project Status

**Completed.** The simulator builds and runs with the traffic simulation, adaptive signal system, pedestrian movement, interactive controls, and day/night rendering features described above.

---

**C++23 · OpenGL 3.3 · GLSL · Real-Time Traffic Simulation**
