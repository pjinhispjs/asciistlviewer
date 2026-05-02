# STL Terminal Viewer

A command-line tool for viewing 3D STL (Stereolithography) models directly in your terminal, rendered as shaded ASCII art or grayscale color.

## Features

-   **STL File Support:** Loads both ASCII and Binary STL file formats.
-   **Shaded ASCII Art:** Renders 3D models as shaded ASCII art, using a character ramp to represent depth and lighting.
-   **Grayscale Color Output:** Optional output in 256-color grayscale, combining character shading with color for enhanced depth perception (requires a compatible terminal).
-   **Aspect Ratio Correction:** Scales the rendered model to fit your terminal window while maintaining correct proportions, preventing distortion.
-   **Back-face Culling:** Improves visual clarity by not drawing surfaces that are facing away from the camera.
-   **User-Defined Camera:** Specify custom rotation angles around the X, Y, and Z axes via command-line arguments to view the model from any desired orientation.
-   **Interactive Mode:** Explore models in real-time with keyboard controls for rotation.
-   **Verbose Output:** A flag to show detailed loading, processing, and debugging information.

## How to Use

### 1. Build the Program

Navigate to the project directory and use `make` to compile:

```bash
make
```

### 2. Basic Usage

To view an STL file:

```bash
./stl_viewer <path_to_stl_file>
```

Example:
```bash
./stl_viewer 3DBenchy.stl
```

### 3. Command-Line Options

The program supports several command-line flags:

-   `-v`, `--verbose`: Enable verbose output, showing detailed loading and processing information.
-   `-c`, `--color`: Enable 256-color grayscale output. (Requires a compatible terminal).
-   `-i`, `--interactive`: Launch the viewer in interactive mode for real-time rotation.
-   `-rx <deg>`: Set the initial rotation around the X-axis in degrees. Default: -30.
-   `-ry <deg>`: Set the initial rotation around the Y-axis in degrees. Default: 45.
-   `-rz <deg>`: Set the initial rotation around the Z-axis in degrees. Default: 0.
-   `-o <filename>`, : Output to a file instead of stdout

**Combined Example:**
```bash
./stl_viewer -v -c -rx 10 -ry 60 -rz 0 3DBenchy.stl
```

### 4. Interactive Mode Controls

When running with the `-i` or `--interactive` flag, you can control the model's rotation using the keyboard:

-   `w`, `k`, or **Up Arrow**: Rotate around X-axis (pitch up)
-   `s`, `j`, or **Down Arrow**: Rotate around X-axis (pitch down)
-   `a`, `h`, or **Left Arrow**: Rotate around Y-axis (yaw left)
-   `d`, `l`, or **Right Arrow**: Rotate around Y-axis (yaw right)
-   `z`: Rotate around Z-axis (roll counter-clockwise)
-   `x`: Rotate around Z-axis (roll clockwise)
-   `Spacebar`: Reset view to default (X: -30, Y: 45, Z: 0)
-   `q` or **Esc**: Quit interactive mode

### 5. Dependencies

-   **C++ Compiler:** `g++` (C++17 or newer recommended).
-   **`make`:** Build automation tool.
-   **`termios.h`:** (Linux/macOS) for non-blocking terminal input in interactive mode.
-   **`pre-commit`:** (Optional, for development) To enforce code style with `clang-format`.

## Future Ideas

For potential future enhancements and development ideas, please refer to [FEATURE_IDEAS.md](FEATURE_IDEAS.md).
