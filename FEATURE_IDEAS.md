# STL Terminal Viewer - Feature Ideas

This document outlines potential future enhancements for the STL terminal viewer program.

## Rendering Improvements (Visual Quality & Detail)

1.  **User-Defined View/Camera Controls:**
    *   Allow users to specify camera rotation angles (e.g., around X, Y, or Z axes) via command-line arguments. This would enable viewing the model from any desired orientation.
    *   **Current status:** Starting implementation.
2.  **Perspective Projection:**
    *   Implement a perspective projection instead of the current orthographic projection, making objects appear to recede into the distance for added realism.
3.  **Custom Light Source Position:**
    *   Allow defining the direction of the light source via command-line arguments to explore different lighting effects.
4.  **Full-Color Shading (Beyond Grayscale):**
    *   Expand color output to use a wider range of the 256-color palette (or true color) for more vibrant and informative visual output.
5.  **Braille Character Rendering:**
    *   Utilize Unicode Braille characters to achieve a significantly higher effective resolution in the terminal display.

## Functionality & Usability

6.  **Output to File:**
    *   Add an option (e.g., `-o <filename>`) to save the generated ASCII/color art directly to a text file.
7.  **Interactive Mode:**
    *   Implement an interactive mode allowing real-time rotation, zooming, and panning using keyboard input (likely requires a library like `ncurses`).

## Error Handling & Robustness

8.  **More Specific STL Parsing Errors:**
    *   Provide more detailed error messages when STL file parsing fails, indicating the exact nature of the problem.
9.  **File Not Found/Permissions:**
    *   Improve user-friendly messages for common file-related errors.
