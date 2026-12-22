# Life Simulation

**A real-time, agent-based ecosystem built in C++ and OpenGL: rabbits forage, foxes hunt, offspring inherit traits, and the resulting population dynamics are recorded for analysis.**

Explore a procedurally generated world, inspect individual animals, and follow how survival and reproduction change the composition of the population over time.

[Gallery](#gallery) · [Features](#features) · [Build & run](#build--run) · [Controls](#controls) · [Simulation model](#simulation-model) · [Analytics](#analytics) · [Project layout](#project-layout)

## Gallery

### Population dynamics

![Recorded rabbit and fox population dynamics](population-dynamics.png)

An existing recorded run shows the rabbit population declining while fox numbers initially rise, followed by the eventual loss of both populations. This is an example trajectory, **not** a claim of a stable predator–prey cycle or a universal outcome.

The images below are the project's existing analytics exports, not newly captured screenshots of the 3D scene. Their exact source revision and random seed are not recorded here.

### Population composition

| Rabbits | Foxes |
| :---: | :---: |
| [![Rabbit population composition by sex and juvenile status](rabbit-population-composition.png)](rabbit-population-composition.png) | [![Fox population composition by sex and juvenile status](fox-population-composition.png)](fox-population-composition.png) |

**Reading these plots:** males and females include juveniles. The children series is an overlapping age category, not a third disjoint population. Total population is males + females; do not add children again.

### Inherited traits

| Average speed trait | Average eyesight trait |
| :---: | :---: |
| [![Average speed trait over simulation time](average-speed.png)](average-speed.png) | [![Average eyesight trait over simulation time](average-eyesight.png)](average-eyesight.png) |

| Average attractiveness trait | Average gestation trait |
| :---: | :---: |
| [![Average attractiveness trait over simulation time](average-attractiveness.png)](average-attractiveness.png) | [![Average gestation trait over simulation time](average-gestation-period.png)](average-gestation-period.png) |

These curves summarize trait values of **living animals**, including children. The speed plot is a mean speed parameter, not measured instantaneous velocity. Changing averages can reflect inheritance, mutation, births, and selective deaths; the plots alone do not establish adaptation. The plotting script suppresses trait averages after a species becomes extinct.

## Features

### A living world

- **Procedural terrain:** fractal Brownian motion over a Perlin-noise-based height field, with land/water classification.
- **Distributed scenery and resources:** Poisson-disk sampling for trees and valid animal/resource spawn locations.
- **Predator–prey behavior:** rabbits search for carrots and avoid foxes; foxes acquire and pursue rabbit targets.
- **Individual needs:** hunger, thirst, reproductive urge, rest, escape, and juvenile-growth timers affect decisions.
- **Reproduction:** probabilistic mating, pregnancy, litters, and offspring growth.
- **Trait inheritance:** speed, eyesight, attractiveness, and gestation values are inherited with mutation and configured bounds.

### Rendering and interaction

- **FBX model loading** through Assimp for rabbits, foxes, trees, and carrots.
- **Skeletal animation** with animation transitions for animal behaviors.
- **Instanced rendering** and shader-storage buffers for per-animal model and bone matrices.
- **OpenMP animation updates** on the CPU; animal behavior is currently updated in sequential loops.
- **Free-flight camera**, body wireframe toggle, FPS HUD, and timestamped PNG screenshots.
- **Animal inspector:** click an animal to see needs, traits, life stage, behavioral state, and pregnancy/growth information.

### Analysis

- Per-frame CSV logging of population counts and average traits.
- A self-contained **Plotly HTML dashboard** with zoom, hover, and PNG export.
- Seven existing graph images suitable for inline viewing on GitHub.

## Build & run

### Requirements

The supplied build task targets **Windows with MinGW-w64 / GCC**.

| Dependency | Purpose | Included in this checkout? |
| --- | --- | --- |
| C++17-capable GCC / MinGW-w64 | Build the application | Install separately |
| OpenMP support | Parallel animation updates | Required in the compiler/toolchain |
| OpenGL 4.3 Core-capable driver | Rendering and shader-storage buffers | Provided by the graphics driver |
| GLFW | Window, context, and input | Headers and MinGW libraries supplied |
| GLAD | OpenGL function loading | Supplied |
| GLM | Vectors, matrices, and quaternions | Supplied |
| Assimp | FBX meshes, skeletons, and animation | **Not found in the inspected `include/` or `lib/` folders** |
| Python + pandas + Plotly | Analytics dashboard | Optional; install separately |

Install Assimp for the **same architecture and compatible toolchain** as your compiler. Make its headers and libraries discoverable by GCC, and make any required runtime DLLs discoverable by Windows. Mixing MSVC-built libraries with a MinGW build may require a compatible replacement.

### Build from PowerShell

Run from the repository root, after configuring Assimp:

```powershell
New-Item -ItemType Directory -Force build | Out-Null

g++ -std=c++17 -O2 -fopenmp -Iinclude -Llib `
    src/main.cpp src/stb_image.cpp src/glad.c `
    -o build/main.exe -lglfw3 -lgdi32 -lopengl32 -lassimp
```

If Assimp is installed outside the compiler's default search paths, add the corresponding `-I".../include"` and `-L".../lib"` arguments before the source/library arguments. The library name must match the Assimp build you installed.

### Before launching: preserve the existing log

**Starting the application truncates `simulation_log.csv`.** Back up the recorded data before running a new simulation:

```powershell
if (Test-Path simulation_log.csv) {
    $stamp = Get-Date -Format "yyyyMMdd-HHmmss-fff"
    Copy-Item simulation_log.csv "simulation_log-$stamp.csv"
}

.\build\main.exe
```

Keep the **working directory at the repository root**. FBX assets and shader paths are loaded relative to it. Required model files are `rabbit.fbx`, `fox.fbx`, `tree.fbx`, and `carrot.fbx`.

If your GLFW build is dynamically linked, make `glfw3.dll` available beside the executable or on `PATH`; this checkout has a copy at its root. The same applies to Assimp and any of its runtime dependencies.

### VS Code

1. Open the repository folder in VS Code.
2. Configure GCC and Assimp as above.
3. Use **Terminal → Run Build Task → Build OpenGL Project** (`Ctrl+Shift+B`).
4. Launch `build/main.exe` from a terminal at the repository root, after backing up the log.

The task is defined in [.vscode/tasks.json](.vscode/tasks.json). Add `-std=c++17` if your compiler defaults to an older standard. A separate **Generate Simulation Graphs** task invokes the analytics script through the Windows `py` launcher.

> These instructions follow the inspected source and build task; they are not a claim of a newly verified build. There is no top-level CMake configuration in this checkout. Other platforms require compatible libraries and different linker flags. The current window title is `LearnOpenGL`, even though the project is Life Simulation.

## Controls

| Input | Action |
| --- | --- |
| **W / A / S / D** | Move the camera in camera mode |
| **Mouse movement** | Look around in camera mode |
| **Mouse wheel** | Adjust perspective field of view in camera mode |
| **Tab** | Switch between captured-cursor camera mode and free-cursor inspection mode |
| **Left click** | Select an animal in inspection mode |
| **Z** | Toggle wireframe rendering in camera mode |
| **P** | Save a timestamped PNG screenshot in camera mode |
| **Esc** | Close the application, unless an active HUD edit consumes the key |

Inspection mode disables camera movement, mouse-look, zoom, and the polling-based `Z` / `P` controls. **The simulation continues running while inspecting animals.** The current main loop does not implement a pause/resume shortcut.

The inspector displays the selected animal's species, sex, slot ID, adult/child status, behavior, hunger, thirst, reproductive urge, inherited traits, and relevant timers. Slot IDs can be reused; the internal handle also includes a generation counter to reject stale references.

## Simulation model

### World and resources

The default terrain is a **64 × 64** grid. A noise-derived height below zero marks water, and animals reject movement into water or outside the world bounds. Trees and initial spawn points are distributed with Poisson-disk sampling.

Carrots are a replenished resource, not independently simulated plants. The application adds carrots toward a target based on occupied rabbit slots, bounded by valid spawn locations; that slot count can temporarily include animals waiting for their death animation to finish. Existing excess carrots are not immediately removed merely because the target decreases.

### Perception and hunting

Spatial hashing and ordered circular cell offsets support searches for food, water, mates, and predators. Fox hunting also uses a persistent prey handle, pursuit-progress checks, target rejection timers, and claim counts intended to distribute pursuit among available prey.

Hunt outcomes are checked against actual positions after updates. A successful hunter receives the food reward, and the rabbit enters its death animation before its slot is reclaimed.

### Mating and offspring

Mating requires compatible species, adult living animals, proximity, sufficient reproductive urge, and eligible rest/escape/pregnancy state. Its success probability combines attractiveness with a hunger-based fitness factor.

For each offspring:

- Sex is selected randomly.
- A child is spawned near its mother, subject to capacity.
- Speed, eyesight, and attractiveness are selected from a parental value, modified by a gestation-dependent factor and Gaussian mutation, then clamped.
- Gestation is inherited from a parent with additive Gaussian mutation and species-specific bounds.
- A juvenile timer determines growth into the adult state.

These are **hand-designed simulation rules**, not a calibrated genetic or ecological model.

### Current defaults

| Setting | Rabbits | Foxes |
| --- | --- | --- |
| Initial population | Up to 200 | Up to 20 |
| Initial sex split | Approximately half male / half female | Approximately half male / half female |
| Storage capacity | `max(512, valid spawn-point count)` | Valid spawn-point count |
| Initial speed trait | 3.0–5.0 | 5.5–7.0 |
| Offspring speed bounds | 1.0–8.0 | 4.5–10.0 |
| Initial eyesight trait | 4.0–6.0 | 5.0–7.0 |
| Offspring eyesight bounds | 2.0–12.0 | 3.0–12.0 |
| Gestation bounds | 5–10 simulation seconds | 8–14 simulation seconds |
| Juvenile duration | 15–22 simulation seconds | 15–25 simulation seconds |
| Requested litter size | 1–3 | 1–3 |

Initial counts depend on the number of valid sampled locations. Actual births can be smaller than requested if species storage is full.

Terrain defaults in [src/main.cpp](src/main.cpp): five octaves, base frequency `0.025`, lacunarity `2`, persistence `0.5`, amplitude `6.5`, and a randomly chosen world seed in `1..500`. Reproduction ranges are in [src/animalKingdom.h](src/animalKingdom.h).

### Time and reproducibility

The main loop uses a variable step capped at **0.05 seconds per rendered frame**. Simulation time is the sum of those capped steps, so under slow rendering it may advance more slowly than wall-clock time.

Animal randomness uses a generator seeded from `std::random_device`. Setting only the terrain seed does not make the complete simulation reproducible. Fixed random seeds, timestep control, run metadata, and repeated trials would be needed for systematic comparisons.

## Analytics

### Generate the dashboard

From the repository root:

```powershell
python -m pip install pandas plotly
python src/plot_simulation.py
```

Or plot a backed-up log:

```powershell
python src/plot_simulation.py simulation_log-YYYYMMDD-HHMMSS-fff.csv
```

The script sorts rows by `Time`, generates seven charts, writes `simulation_graphs.html` beside the chosen CSV, and attempts to open it in your browser. It embeds Plotly JavaScript, so the resulting dashboard is self-contained.

**The dashboard output is overwritten on each plotting run.** Use a separate directory for each CSV when you want to keep multiple dashboard versions.

The existing [simulation_graphs.html](simulation_graphs.html) can be downloaded and opened locally. GitHub's normal repository file view does not execute it as an interactive page. Use local viewing or intentionally publish it through GitHub Pages. The saved HTML is large because the script retains all recorded frames; the PNG gallery is lighter for README viewing.

### Logged quantities

[simulation_log.csv](simulation_log.csv) contains:

- `Frame` and `Time`.
- For each species: living population, male count, female count, and child count.
- Mean speed, eyesight, attractiveness, and gestation traits among living animals.

Logging occurs initially and once per main-loop iteration. Dead animals waiting for removal are excluded from reported living-population statistics. When a species has no living animals, the logger writes zero trait means; the plotting script masks those points.

The dashboard supports hover values, drag-to-zoom, scroll zoom, and PNG export through the Plotly toolbar. Existing PNGs are supplied exports; the script writes HTML rather than automatically creating those seven PNG files.

## Project layout

```text
.
├── src/
│   ├── main.cpp               # Terrain, scene, event resolution, inspector, logging
│   ├── animalKingdom.h        # Animal needs, behavior, genes, reproduction settings
│   ├── speciesManager.h       # Fixed-capacity storage, handles, animation, instancing
│   ├── gridSearch.h           # Spatial perception queries
│   ├── randomPool.h           # Reusable random location IDs
│   ├── perlin.h               # Noise and fractal Brownian motion
│   ├── poissonDiskSampling.h  # Spatially distributed placement
│   ├── meshLoader.h           # Assimp FBX mesh import
│   ├── skeletalAnimation.h    # Skeletons, animation, and blending
│   ├── camera.h               # Free-flight camera
│   ├── hud.h                  # HUD and interaction primitives
│   ├── objects.h              # Meshes and transforms
│   ├── shader.h               # Shader loading and uniforms
│   ├── *.vs / *.fs            # Terrain, scenery, and animal shaders
│   ├── glad.c                 # OpenGL loader
│   ├── stb_image.cpp          # Screenshot writer implementation
│   └── plot_simulation.py     # Plotly analytics dashboard
├── include/                   # Supplied GLAD, GLFW, GLM, and supporting headers
├── lib/                       # Supplied GLFW libraries
├── .vscode/                   # Editor/build and plotting tasks
├── rabbit.fbx / fox.fbx        # Animated animal assets
├── tree.fbx / carrot.fbx       # Scenery and food assets
├── simulation_log.csv         # Recorded simulation statistics
├── simulation_graphs.html     # Interactive analytics export
└── *.png                      # Existing graph exports used in this README
```

## Scope and limitations

This project is an interactive artificial-life sandbox, not a validated model of real rabbit/fox ecology.

- Population outcomes depend on hand-tuned needs, breeding, food replenishment, capacities, and random initialization.
- Predator–prey behavior does not imply that stable oscillations will occur; the supplied run ends in extinction.
- Trait averages alone cannot distinguish selection, drift, and population-composition changes.
- No validated biological units or calibration are established here.
- Performance and ecological conclusions would require controlled repeated runs, not a single graph.
- Animation names and skeleton expectations depend on the bundled FBX assets; arbitrary replacements may require code changes.

## Built with

**C++17 · OpenGL · GLFW · GLAD · GLM · Assimp · OpenMP · stb_image_write · Python · pandas · Plotly**

Third-party libraries and model assets retain their respective licenses. No project-level license file was present in the inspected checkout. Choose an appropriate license for original code and document the provenance/licensing of the FBX models before distributing them for reuse.
