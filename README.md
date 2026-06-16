# STL Terminal Viewer

![stlviewer screenshot](screenshots/example.gif)

A command-line tool for viewing 3D STL (Stereolithography) models directly in the terminal, rendered as ASCII art.

## Features

- **Format Support:** Parses both ASCII and Binary STL file formats.
- **Rendering Engine:** Maps 3D models to a character-intensity ramp based on depth and directional lighting calculation.
- **Terminal Optimization:** Auto-scales viewport to terminal dimensions while preserving model aspect ratio. Implements back-face culling to eliminate hidden surfaces.
- **Interactive Controls:** Supports real-time viewport manipulation (pitch, yaw, roll) via non-blocking terminal input (`termios.h`).

## Usage

### Build

Navigate to the project directory and use `make` to compile:

```bash
make
```

### Execution


```bash
./stl_viewer <path_to_stl_file>
```

Example:
```bash
./stl_viewer 3DBenchy.stl
```

### Command-Line Options

-   `-v`, `--verbose`: Enable verbose output
-   `-c`, `--color`: Enable 256-color grayscale shading
-   `-i`, `--interactive`: Launches real-time keyboard rotation mode
-   `-rx / -ry / -rz ` : Sets initial camera rotation angle(s) in degrees
-   `-o <filename>`, : Output to a file instead of stdout

**Combined Example:**
```bash
./stl_viewer -v -c -rx 10 -ry 60 -rz 0 3DBenchy.stl
```

Interactive Controls

When running in interactive mode (-i), use the following keybindings:

-    Pitch (X-Axis): `w / k / Up Arrow (up) | s / j / Down Arrow (down)`
-    Yaw (Y-Axis): `a / h / Left Arrow (left) | d / l / Right Arrow (right)`
-    Roll (Z-Axis): `z (counter-clockwise) | x (clockwise)`
-    `Spacebar`: Reset viewport to default (-rx -30 -ry 45 -rz 0)
-    `q / Esc`: Exit viewer

### Dependencies

-    C++17 compliant compiler (g++)
-    GNU make
-    POSIX termios.h (required for interactive mode non-blocking input)
