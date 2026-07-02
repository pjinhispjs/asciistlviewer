#include <algorithm>
#include <cmath>
#include <cstdint>
#include <fstream>
#include <iostream>
#include <limits>
#include <sstream>
#include <string>
#include <sys/ioctl.h>
#include <termios.h>
#include <unistd.h>
#include <vector>

bool g_verbose = false;
bool g_enable_color = false;
bool g_interactive_mode = false;
float g_interactive_speed = 5.0f;

std::string g_output_filename;
int g_output_width = 0;
int g_output_height = 0;

// Defaults for isometric view
const float DEFAULT_X = -120.0;
const float DEFAULT_Y = 0.0;
const float DEFAULT_Z = 30.0;

// Sanity cap on triangle count read from an untrusted binary STL header, to
// avoid a crafted/sparse file driving a multi-gigabyte allocation. Far above
// any real-world print file (e.g. 3DBenchy.stl is ~225k triangles).
const uint32_t MAX_TRIANGLES = 20'000'000;

// Global camera rotation angles in degrees
float g_cam_rot_x_deg = DEFAULT_X;
float g_cam_rot_y_deg = DEFAULT_Y;
float g_cam_rot_z_deg = DEFAULT_Z;

// Represents a 3D vector or point.
struct Vec3f {
  float x, y, z;

  Vec3f(float _x = 0.0f, float _y = 0.0f, float _z = 0.0f)
      : x(_x), y(_y), z(_z) {}

  Vec3f operator+(const Vec3f &other) const {
    return {x + other.x, y + other.y, z + other.z};
  }

  Vec3f operator-(const Vec3f &other) const {
    return {x - other.x, y - other.y, z - other.z};
  }

  Vec3f operator*(float scalar) const {
    return {x * scalar, y * scalar, z * scalar};
  }

  // Dot product
  float dot(const Vec3f &other) const {
    return x * other.x + y * other.y + z * other.z;
  }
};

// Represents a single triangle (facet) in the STL mesh.
struct Triangle {
  Vec3f normal;
  Vec3f v1;
  Vec3f v2;
  Vec3f v3;
};

// Represents the entire STL mesh.
struct STLMesh {
  std::string name;
  std::vector<Triangle> triangles;
};

// Represents an axis-aligned bounding box.
struct BoundingBox {
  Vec3f min = {std::numeric_limits<float>::max(),
               std::numeric_limits<float>::max(),
               std::numeric_limits<float>::max()};
  Vec3f max = {std::numeric_limits<float>::lowest(),
               std::numeric_limits<float>::lowest(),
               std::numeric_limits<float>::lowest()};
};

BoundingBox calculateBoundingBox(const STLMesh &mesh) {
  BoundingBox bbox;
  if (mesh.triangles.empty()) {
    return bbox;
  }

  auto update_minmax = [&](const Vec3f &v) {
    bbox.min.x = std::min(bbox.min.x, v.x);
    bbox.min.y = std::min(bbox.min.y, v.y);
    bbox.min.z = std::min(bbox.min.z, v.z);
    bbox.max.x = std::max(bbox.max.x, v.x);
    bbox.max.y = std::max(bbox.max.y, v.y);
    bbox.max.z = std::max(bbox.max.z, v.z);
  };

  for (const auto &tri : mesh.triangles) {
    update_minmax(tri.v1);
    update_minmax(tri.v2);
    update_minmax(tri.v3);
  }
  return bbox;
}

struct Matrix4x4 {
  float m[4][4];

  Matrix4x4() {
    for (int i = 0; i < 4; ++i) {
      for (int j = 0; j < 4; ++j) {
        m[i][j] = (i == j) ? 1.0f : 0.0f;
      }
    }
  }

  // Matrix multiplication
  Matrix4x4 operator*(const Matrix4x4 &other) const {
    Matrix4x4 result;
    for (int i = 0; i < 4; ++i) {
      for (int j = 0; j < 4; ++j) {
        result.m[i][j] = 0.0f;
        for (int k = 0; k < 4; ++k) {
          result.m[i][j] += m[i][k] * other.m[k][j];
        }
      }
    }
    return result;
  }

  // Transform a Vec3f (assuming w=1)
  Vec3f operator*(const Vec3f &v) const {
    Vec3f result;
    result.x = m[0][0] * v.x + m[0][1] * v.y + m[0][2] * v.z + m[0][3];
    result.y = m[1][0] * v.x + m[1][1] * v.y + m[1][2] * v.z + m[1][3];
    result.z = m[2][0] * v.x + m[2][1] * v.y + m[2][2] * v.z + m[2][3];
    float w = m[3][0] * v.x + m[3][1] * v.y + m[3][2] * v.z + m[3][3];
    // Normalize if w is not 1 (e.g. perspective projection)
    if (w != 0.0f && w != 1.0f) {
      result.x /= w;
      result.y /= w;
      result.z /= w;
    }
    return result;
  }
};

Matrix4x4 makeTranslationMatrix(float x, float y, float z) {
  Matrix4x4 mat;
  mat.m[0][3] = x;
  mat.m[1][3] = y;
  mat.m[2][3] = z;
  return mat;
}

Matrix4x4 makeScalingMatrix(float x, float y, float z) {
  Matrix4x4 mat;
  mat.m[0][0] = x;
  mat.m[1][1] = y;
  mat.m[2][2] = z;
  return mat;
}

Matrix4x4 makeRotationXMatrix(float angle_rad) {
  Matrix4x4 mat;
  float c = std::cos(angle_rad);
  float s = std::sin(angle_rad);
  mat.m[1][1] = c;
  mat.m[1][2] = -s;
  mat.m[2][1] = s;
  mat.m[2][2] = c;
  return mat;
}

Matrix4x4 makeRotationYMatrix(float angle_rad) {
  Matrix4x4 mat;
  float c = std::cos(angle_rad);
  float s = std::sin(angle_rad);
  mat.m[0][0] = c;
  mat.m[0][2] = s;
  mat.m[2][0] = -s;
  mat.m[2][2] = c;
  return mat;
}

Matrix4x4 makeRotationZMatrix(float angle_rad) {
  Matrix4x4 mat;
  float c = std::cos(angle_rad);
  float s = std::sin(angle_rad);
  mat.m[0][0] = c;
  mat.m[0][1] = -s;
  mat.m[1][0] = s;
  mat.m[1][1] = c;
  return mat;
}

char characterRamp(float dp) {
  if (dp > 0.8)
    return '@';
  if (dp > 0.6)
    return '#';
  if (dp > 0.4)
    return '%';
  if (dp > 0.2)
    return '*';
  if (dp > 0.0)
    return '+';
  if (dp > -0.2)
    return ';';
  if (dp > -0.5)
    return ':';
  if (dp > -0.8)
    return ',';
  return '.';
}

// Normalize the mesh to a unit cube
void normalizeMesh(STLMesh &mesh, const BoundingBox &bbox) {
  if (mesh.triangles.empty()) {
    return;
  }

  Vec3f center = {(bbox.min.x + bbox.max.x) / 2.0f,
                  (bbox.min.y + bbox.max.y) / 2.0f,
                  (bbox.min.z + bbox.max.z) / 2.0f};

  Vec3f size = {bbox.max.x - bbox.min.x, bbox.max.y - bbox.min.y,
                bbox.max.z - bbox.min.z};

  float max_dim = std::max({size.x, size.y, size.z});
  // Avoid division by zero for single point objects
  if (max_dim == 0.0f)
    max_dim = 1.0f;

  // Scale to fit within approx [-1, 1] range, and translate to origin
  Matrix4x4 transform_matrix =
      makeScalingMatrix(2.0f / max_dim, 2.0f / max_dim, 2.0f / max_dim) *
      makeTranslationMatrix(-center.x, -center.y, -center.z);

  for (auto &tri : mesh.triangles) {
    tri.v1 = transform_matrix * tri.v1;
    tri.v2 = transform_matrix * tri.v2;
    tri.v3 = transform_matrix * tri.v3;
  }
}

void renderMeshToTerminal(const STLMesh &mesh,
                          std::ostream &output_stream = std::cout,
                          int custom_width = 0, int custom_height = 0) {

  // Get terminal dimensions or use custom dimensions
  int term_width, term_height;

  if (custom_width > 0 && custom_height > 0) {
    // Use custom dimensions for file output
    term_width = custom_width;
    term_height = custom_height;
    if (g_verbose) {
      std::cout << "Using custom dimensions: " << custom_width << "x"
                << custom_height << std::endl;
    }
  } else {
    // Use terminal dimensions
    winsize ws;
    if (ioctl(STDOUT_FILENO, TIOCGWINSZ, &ws) == -1) {
      ws.ws_col = 80;
      ws.ws_row = 40;
      if (g_verbose) {
        std::cerr
            << "Warning: Could not get terminal size. Defaulting to 80x40."
            << std::endl;
      }
    }
    term_width = ws.ws_col;
    // Leave some lines for prompt
    term_height = ws.ws_row - 2;
  }

  // Ensure minimum size for rendering
  if (term_width < 10 || term_height < 10) {
    if (g_verbose) {
      std::cerr << "Terminal too small to render." << std::endl;
    }

    return;
  }

  // Create character buffer and Z-buffer
  std::vector<std::string> char_buffer(term_height,
                                       std::string(term_width, ' '));
  std::vector<std::vector<int>> color_buffer(term_height,
                                             std::vector<int>(term_width, -1));
  std::vector<std::vector<float>> z_buffer(
      term_height,
      std::vector<float>(term_width, std::numeric_limits<float>::max()));

  // Define camera/view transformation
  const float PI = std::acos(-1.0f);
  Matrix4x4 view_matrix = makeRotationXMatrix(g_cam_rot_x_deg * PI / 180.0f) *
                          makeRotationYMatrix(g_cam_rot_y_deg * PI / 180.0f) *
                          makeRotationZMatrix(g_cam_rot_z_deg * PI / 180.0f);

  // Simple fixed light source
  Vec3f light_dir(0.0f, 0.5f, -1.0f);

  // Normalize light direction
  float light_mag = std::sqrt(light_dir.dot(light_dir));
  light_dir = light_dir * (1.0f / light_mag);

  // Character aspect ratio (width / height).  Common for terminals is 0.5
  // (half-width chars).
  const float CHAR_ASPECT_RATIO = 0.5f;

  // Calculate uniform scale to fit model (normalized to [-1,1]) into terminal
  // maintaining aspect ratio
  float scale_x_factor = (float)term_width / 2.0f;
  float scale_y_factor = (float)term_height / 2.0f;

  // Adjust scale_x_factor by CHAR_ASPECT_RATIO to make X units visually match Y
  // units
  scale_x_factor /= CHAR_ASPECT_RATIO;

  // Use the smaller of the two scale factors to ensure the model fits without
  // distortion
  float uniform_scale = std::min(scale_x_factor, scale_y_factor);

  // Grayscale color ramp for 256-color terminals
  const int COLOR_MIN = 232;
  const int COLOR_MAX = 255;

  const int COLOR_RANGE = COLOR_MAX - COLOR_MIN;

  for (const auto &tri : mesh.triangles) {
    Vec3f v1_view = view_matrix * tri.v1;
    Vec3f v2_view = view_matrix * tri.v2;
    Vec3f v3_view = view_matrix * tri.v3;

    Vec3f normal_view = view_matrix * tri.normal;

    if (normal_view.dot(v1_view) < 0) {
      // Simple back-face culling (could be refined)
      continue;
    }

    // Dot product for shading
    float dp = normal_view.dot(light_dir);
    // Use character ramp for more detail
    char current_char = characterRamp(dp);

    // -1 means no specific color
    int current_color = -1;

    if (g_enable_color) {
      // Map dp from [-1, 1] to [COLOR_MIN, COLOR_MAX]
      current_color =
          static_cast<int>(((dp + 1.0f) / 2.0f) * COLOR_RANGE + COLOR_MIN);
      current_color = std::clamp(current_color, COLOR_MIN, COLOR_MAX);
    }

    auto to_screen = [&](const Vec3f &v) {
      // Apply uniform scale and translate to center of terminal
      // X-coordinates need to be adjusted by CHAR_ASPECT_RATIO
      int screen_x = static_cast<int>(
          (v.x * uniform_scale / CHAR_ASPECT_RATIO) + (term_width / 2.0f));
      int screen_y =
          static_cast<int>((-v.y * uniform_scale) + (term_height / 2.0f));
      return Vec3f((float)screen_x, (float)screen_y, v.z);
    };

    Vec3f p1 = to_screen(v1_view);
    Vec3f p2 = to_screen(v2_view);
    Vec3f p3 = to_screen(v3_view);

    int min_x = std::max(0, static_cast<int>(std::min({p1.x, p2.x, p3.x})));
    int max_x =
        std::min(term_width - 1,
                 static_cast<int>(std::ceil(std::max({p1.x, p2.x, p3.x}))));

    int min_y = std::max(0, static_cast<int>(std::min({p1.y, p2.y, p3.y})));
    int max_y =
        std::min(term_height - 1,
                 static_cast<int>(std::ceil(std::max({p1.y, p2.y, p3.y}))));

    float area = (p2.y - p3.y) * (p1.x - p3.x) + (p3.x - p2.x) * (p1.y - p3.y);

    if (std::abs(area) < std::numeric_limits<float>::epsilon()) {
      continue;
    }

    for (int y = min_y; y <= max_y; ++y) {
      for (int x = min_x; x <= max_x; ++x) {
        float w1 =
            ((p2.y - p3.y) * (x - p3.x) + (p3.x - p2.x) * (y - p3.y)) / area;
        float w2 =
            ((p3.y - p1.y) * (x - p1.x) + (p1.x - p3.x) * (y - p1.y)) / area;
        float w3 = 1.0f - w1 - w2;

        if (w1 >= 0 && w2 >= 0 && w3 >= 0) {
          float z = w1 * p1.z + w2 * p2.z + w3 * p3.z;
          if (x >= 0 && x < term_width && y >= 0 && y < term_height &&
              z < z_buffer[y][x]) {
            z_buffer[y][x] = z;
            char_buffer[y][x] = current_char;
            color_buffer[y][x] = current_color;
          }
        }
      }
    }
  }

  // Print the buffer
  // ANSI escape code for resetting color
  const std::string RESET_COLOR = "\033[0m";
  for (int y = 0; y < term_height; ++y) {
    std::string line_to_print;
    int current_print_color = -1;

    for (int x = 0; x < term_width; ++x) {
      if (color_buffer[y][x] != current_print_color) {
        if (current_print_color != -1) {
          // If there was a color, reset it
          line_to_print += RESET_COLOR;
        }

        // If new color, apply it
        if (color_buffer[y][x] != -1) {
          line_to_print +=
              "\033[38;5;" + std::to_string(color_buffer[y][x]) + "m";
        }

        current_print_color = color_buffer[y][x];
      }
      line_to_print += char_buffer[y][x];
    }

    if (current_print_color != -1) {
      // Reset color at end of line if needed
      line_to_print += RESET_COLOR;
    }

    output_stream << line_to_print << '\n';
  }

  if (g_verbose) {
    std::cout << "\nRendered " << mesh.triangles.size() << " triangles.\n"
              << std::endl;
  }
}

bool readBinary(std::ifstream &file, STLMesh &mesh,
                uint32_t num_triangles_expected) {
  mesh.triangles.reserve(num_triangles_expected);

  for (uint32_t i = 0; i < num_triangles_expected; ++i) {
    Triangle tri;
    file.read(reinterpret_cast<char *>(&tri.normal), sizeof(Vec3f));
    file.read(reinterpret_cast<char *>(&tri.v1), sizeof(Vec3f));
    file.read(reinterpret_cast<char *>(&tri.v2), sizeof(Vec3f));
    file.read(reinterpret_cast<char *>(&tri.v3), sizeof(Vec3f));

    uint16_t attribute_byte_count;
    file.read(reinterpret_cast<char *>(&attribute_byte_count),
              sizeof(attribute_byte_count));

    if (!file)
      return false;
    mesh.triangles.push_back(tri);
  }
  return true;
}

bool readAscii(std::ifstream &file, STLMesh &mesh) {
  std::string line, keyword;

  if (!std::getline(file, line)) {
    std::cerr << "Error: Empty ASCII STL file." << std::endl;
    return false;
  }
  std::stringstream ss(line);
  ss >> keyword >> mesh.name;

  // Reads the next line and confirms it starts with expected_keyword (e.g.
  // "outer loop", "endloop", "endfacet"). Fails loudly instead of silently
  // parsing garbage on truncated/malformed input.
  auto expectLine = [&](const char *expected_keyword) -> bool {
    if (!std::getline(file, line)) {
      std::cerr << "Error: Unexpected end of ASCII STL file (expected '"
                << expected_keyword << "')." << std::endl;
      return false;
    }
    std::stringstream line_ss(line);
    std::string kw;
    line_ss >> kw;
    if (kw != expected_keyword) {
      std::cerr << "Error: Expected '" << expected_keyword << "' but found '"
                << line << "' in ASCII STL." << std::endl;
      return false;
    }
    return true;
  };

  auto readVertex = [&](Vec3f &out) -> bool {
    if (!std::getline(file, line)) {
      std::cerr << "Error: Unexpected end of ASCII STL file (expected "
                   "'vertex')."
                << std::endl;
      return false;
    }
    std::stringstream line_ss(line);
    std::string kw;
    line_ss >> kw;
    if (kw != "vertex" || !(line_ss >> out.x >> out.y >> out.z)) {
      std::cerr << "Error: Malformed 'vertex' line in ASCII STL: '" << line
                << "'" << std::endl;
      return false;
    }
    return true;
  };

  while (std::getline(file, line)) {
    std::stringstream line_ss(line);
    line_ss >> keyword;
    if (keyword == "endsolid")
      break;
    if (keyword != "facet")
      continue;

    Triangle tri;
    std::string normal_kw;
    line_ss >> normal_kw;
    if (normal_kw != "normal" ||
        !(line_ss >> tri.normal.x >> tri.normal.y >> tri.normal.z)) {
      std::cerr << "Error: Malformed 'facet normal' line in ASCII STL: '"
                << line << "'" << std::endl;
      return false;
    }

    if (!expectLine("outer") || !readVertex(tri.v1) || !readVertex(tri.v2) ||
        !readVertex(tri.v3) || !expectLine("endloop") ||
        !expectLine("endfacet")) {
      return false;
    }

    mesh.triangles.push_back(tri);
  }
  return true;
}

bool loadStlFile(const std::string &filename, STLMesh &mesh) {
  std::ifstream file(filename, std::ios::binary);
  if (!file.is_open()) {
    std::cerr << "Error: Could not open file " << filename << std::endl;
    return false;
  }

  // Attempt binary detection
  // Read header (80 bytes)
  char header[80];
  file.read(header, 80);
  if (!file) {
    if (g_verbose)
      std::cerr << "Error: Could not read 80-byte header for detection."
                << std::endl;
    return false;
  }

  // Read number of triangles (4 bytes)
  uint32_t num_triangles_binary;
  file.read(reinterpret_cast<char *>(&num_triangles_binary),
            sizeof(num_triangles_binary));
  if (!file) {
    if (g_verbose)
      std::cerr << "Error: Could not read number of triangles for detection."
                << std::endl;
    return false;
  }

  // Get actual file size
  file.seekg(0, std::ios::end);
  std::streampos file_size_pos = file.tellg();
  // Reset file pointer
  file.seekg(0, std::ios::beg);

  // Calculate expected binary size
  // 80 bytes (header) + 4 bytes (num_triangles) + num_triangles * 50 bytes (per
  // triangle)
  uint64_t expected_binary_size =
      80ULL + 4ULL + (uint64_t)num_triangles_binary * 50ULL;

  if (static_cast<uint64_t>(file_size_pos) == expected_binary_size) {
    if (num_triangles_binary > MAX_TRIANGLES) {
      std::cerr << "Error: Binary STL claims " << num_triangles_binary
                << " triangles, which exceeds the supported limit of "
                << MAX_TRIANGLES << "." << std::endl;
      return false;
    }
    if (g_verbose)
      std::cout << "Detected Binary STL file by size match." << std::endl;
    file.seekg(84, std::ios::beg); // Position after header and triangle count
    return readBinary(file, mesh, num_triangles_binary);
  }

  // Fallback to ASCII detection if not binary
  // Rewind to check for "solid" keyword
  file.seekg(0, std::ios::beg);
  char solid_check[6] = {0};
  file.read(solid_check, 5);
  solid_check[5] = '\0';

  if (std::string(solid_check) == "solid") {
    if (g_verbose)
      std::cout << "Detected ASCII STL file by 'solid' keyword." << std::endl;
    file.seekg(0, std::ios::beg); // Rewind to start of file for ASCII parsing
    return readAscii(file, mesh);
  }

  std::cerr << "Error: Unknown or unsupported STL file format for '" << filename
            << "'" << std::endl;
  return false;
}

void runInteractiveMode(STLMesh &mesh) {
  // Save original terminal settings
  struct termios old_tio, new_tio;
  tcgetattr(STDIN_FILENO, &old_tio);
  new_tio = old_tio;

  // Set new terminal settings for raw mode
  // ICANON disables canonical mode (line buffering)
  // ECHO disables echoing typed characters
  // VMIN=0, VTIME=0 makes read() non-blocking
  new_tio.c_lflag &= (~ICANON & ~ECHO);
  new_tio.c_cc[VMIN] = 0;
  new_tio.c_cc[VTIME] = 0;
  tcsetattr(STDIN_FILENO, TCSANOW, &new_tio);

  // Disable cursor blinking
  std::cout << "\033[?25l";

  bool running = true;
  while (running) {
    // Clear screen and move cursor to home
    std::cout << "\033[2J\033[H";

    // Render the current frame
    renderMeshToTerminal(mesh);

    // Handle Input
    char c;
    int bytesRead = read(STDIN_FILENO, &c, 1);
    if (bytesRead > 0) {
      // Check for Arrow keys (multi-byte sequences: ESC [ A/B/C/D)
      // Escape sequence
      if (c == '\033') {
        char seq[3];
        // Non-blocking read for subsequent bytes of sequence
        if (read(STDIN_FILENO, &seq[0], 1) > 0 &&
            read(STDIN_FILENO, &seq[1], 1) > 0) {
          if (seq[0] == '[') {
            switch (seq[1]) {
            case 'A': // Up Arrow
              g_cam_rot_x_deg += g_interactive_speed;
              break;
            case 'B': // Down Arrow
              g_cam_rot_x_deg -= g_interactive_speed;
              break;
            case 'C': // Right Arrow
              g_cam_rot_z_deg += g_interactive_speed;
              break;
            case 'D': // Left Arrow
              g_cam_rot_z_deg -= g_interactive_speed;
              break;
            }
          }
        } else {
          // Escape key
          running = false;
        }
      } else {
        // Single character input
        switch (c) {
        case 'q':
          running = false;
          break; // Quit
        case 'w':
        case 'k':
          g_cam_rot_x_deg += g_interactive_speed;
          break;
        case 's':
        case 'j':
          g_cam_rot_x_deg -= g_interactive_speed;
          break;
        case 'a':
        case 'h':
          g_cam_rot_z_deg -= g_interactive_speed;
          break;
        case 'd':
        case 'l':
          g_cam_rot_z_deg += g_interactive_speed;
          break;
        case 'z':
          // Rotate around Z axis (roll counter-clockwise)
          g_cam_rot_y_deg += g_interactive_speed;
          break;
        case 'x':
          // Rotate around Z axis (roll clockwise)
          g_cam_rot_y_deg -= g_interactive_speed;
          break;
        case ' ':
          // Reset view
          g_cam_rot_x_deg = DEFAULT_X;
          g_cam_rot_y_deg = DEFAULT_Y;
          g_cam_rot_z_deg = DEFAULT_Z;
          break;
        }
      }
    }
    // Small delay to control refresh rate
    // 50ms = 20 FPS
    usleep(50 * 1000);
  }

  // Restore original terminal settings
  tcsetattr(STDIN_FILENO, TCSANOW, &old_tio);
  // Re-enable cursor blinking
  std::cout << "\033[?25h";
}

int main(int argc, char *argv[]) {
  std::string filename;

  auto requireNextArg = [&](int &i, const char *flag) -> std::string {
    if (i + 1 >= argc) {
      std::cerr << "Error: " << flag << " requires an argument" << std::endl;
      std::exit(1);
    }
    return argv[++i];
  };

  auto parseFloatArg = [&](int &i, const char *flag) -> float {
    std::string value = requireNextArg(i, flag);
    try {
      return std::stof(value);
    } catch (const std::exception &) {
      std::cerr << "Error: " << flag << " expects a numeric value, got '"
                << value << "'" << std::endl;
      std::exit(1);
    }
  };

  auto parseIntArg = [&](int &i, const char *flag) -> int {
    std::string value = requireNextArg(i, flag);
    try {
      return std::stoi(value);
    } catch (const std::exception &) {
      std::cerr << "Error: " << flag << " expects an integer value, got '"
                << value << "'" << std::endl;
      std::exit(1);
    }
  };

  for (int i = 1; i < argc; ++i) {
    std::string arg = argv[i];
    if (arg == "-v" || arg == "--verbose") {
      g_verbose = true;
    } else if (arg == "-c" || arg == "--color") {
      g_enable_color = true;
    } else if (arg == "-i" || arg == "--interactive") {
      g_interactive_mode = true;
    } else if (arg == "-rx") {
      g_cam_rot_x_deg = parseFloatArg(i, "-rx");
    } else if (arg == "-ry") {
      g_cam_rot_y_deg = parseFloatArg(i, "-ry");
    } else if (arg == "-rz") {
      g_cam_rot_z_deg = parseFloatArg(i, "-rz");
    } else if (arg == "-o") {
      g_output_filename = requireNextArg(i, "-o");
    } else if (arg == "-w") {
      g_output_width = parseIntArg(i, "-w");
    } else if (arg == "-h") {
      g_output_height = parseIntArg(i, "-h");
    } else {
      filename = arg;
    }
  }

  if (filename.empty()) {
    std::cerr
        << "Usage: " << argv[0]
        << " [-v|--verbose] [-c|--color] [-i|--interactive] [-rx <deg>] [-ry "
           "<deg>] [-rz <deg>] [-o <output_file>] [-w <width>] [-h <height>] "
           "<path_to_stl_file>"
        << std::endl;
    return 1;
  }

  STLMesh mesh;

  if (g_verbose)
    std::cout << "Attempting to load STL file: " << filename << std::endl;
  if (loadStlFile(filename, mesh)) {
    if (g_verbose) {
      std::cout << "Successfully loaded STL file." << std::endl;
      std::cout << "Mesh name: " << (mesh.name.empty() ? "N/A" : mesh.name)
                << std::endl;
      std::cout << "Number of triangles: " << mesh.triangles.size()
                << std::endl;

      BoundingBox bbox = calculateBoundingBox(mesh);
      std::cout << "Bounding Box Min: (" << bbox.min.x << ", " << bbox.min.y
                << ", " << bbox.min.z << ")" << std::endl;
      std::cout << "Bounding Box Max: (" << bbox.max.x << ", " << bbox.max.y
                << ", " << bbox.max.z << ")" << std::endl;
      std::cout << "Bounding Box Size: (" << (bbox.max.x - bbox.min.x) << ", "
                << (bbox.max.y - bbox.min.y) << ", "
                << (bbox.max.z - bbox.min.z) << ")" << std::endl;

      normalizeMesh(mesh, bbox);

      std::cout << "\nMesh normalized to origin and scaled." << std::endl;
      BoundingBox normalized_bbox = calculateBoundingBox(mesh);
      std::cout << "Normalized Bounding Box Min: (" << normalized_bbox.min.x
                << ", " << normalized_bbox.min.y << ", "
                << normalized_bbox.min.z << ")" << std::endl;
      std::cout << "Normalized Bounding Box Max: (" << normalized_bbox.max.x
                << ", " << normalized_bbox.max.y << ", "
                << normalized_bbox.max.z << ")" << std::endl;
      std::cout << "Normalized Bounding Box Size: ("
                << (normalized_bbox.max.x - normalized_bbox.min.x) << ", "
                << (normalized_bbox.max.y - normalized_bbox.min.y) << ", "
                << (normalized_bbox.max.z - normalized_bbox.min.z) << ")"
                << std::endl;
    } else {
      BoundingBox bbox = calculateBoundingBox(mesh);
      normalizeMesh(mesh, bbox);
    }

    if (g_interactive_mode) {
      runInteractiveMode(mesh);
    } else {
      if (!g_output_filename.empty()) {
        std::ofstream output_file(g_output_filename);
        if (!output_file.is_open()) {
          std::cerr << "Error: Could not open output file " << g_output_filename
                    << std::endl;
          return 1;
        }
        renderMeshToTerminal(mesh, output_file, g_output_width,
                             g_output_height);
        output_file.close();
        if (g_verbose) {
          std::cout << "Output saved to " << g_output_filename << std::endl;
        }
      } else {
        renderMeshToTerminal(mesh, std::cout, g_output_width, g_output_height);
      }
    }
  } else {
    if (g_verbose)
      std::cerr << "Error: Failed to load STL file." << std::endl;
    return 1;
  }
  return 0;
}
