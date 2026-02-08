#include <cstdint>
#include <fstream>
#include <iostream>
#include <limits> // Required for std::numeric_limits
#include <sstream>
#include <string>
#include <vector>
#include <cmath> // Required for sin, cos
#include <algorithm> // Required for std::max with initializer_list
#include <sys/ioctl.h> // Required for ioctl to get terminal size
#include <unistd.h> // Required for STDOUT_FILENO

// Represents a 3D vector or point.
struct Vec3f {
  float x, y, z;

  // Constructor with default arguments for convenience
  Vec3f(float _x = 0.0f, float _y = 0.0f, float _z = 0.0f) : x(_x), y(_y), z(_z) {}

  // Simple vector addition
  Vec3f operator+(const Vec3f& other) const {
      return {x + other.x, y + other.y, z + other.z};
  }

  // Simple vector subtraction
  Vec3f operator-(const Vec3f& other) const {
      return {x - other.x, y - other.y, z - other.z};
  }

  // Scalar multiplication
  Vec3f operator*(float scalar) const {
      return {x * scalar, y * scalar, z * scalar};
  }
};

// Represents a single triangle (facet) in the STL mesh.
// It consists of a normal vector and three vertices.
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
    Vec3f min = {std::numeric_limits<float>::max(), std::numeric_limits<float>::max(), std::numeric_limits<float>::max()};
    Vec3f max = {std::numeric_limits<float>::lowest(), std::numeric_limits<float>::lowest(), std::numeric_limits<float>::lowest()};
};

// Function to calculate the bounding box of an STL mesh.
BoundingBox calculateBoundingBox(const STLMesh& mesh) {
    BoundingBox bbox;
    if (mesh.triangles.empty()) {
        return bbox;
    }

    auto update_minmax = [&](const Vec3f& v) {
        bbox.min.x = std::min(bbox.min.x, v.x);
        bbox.min.y = std::min(bbox.min.y, v.y);
        bbox.min.z = std::min(bbox.min.z, v.z);
        bbox.max.x = std::max(bbox.max.x, v.x);
        bbox.max.y = std::max(bbox.max.y, v.y);
        bbox.max.z = std::max(bbox.max.z, v.z);
    };

    for (const auto& tri : mesh.triangles) {
        update_minmax(tri.v1);
        update_minmax(tri.v2);
        update_minmax(tri.v3);
    }
    return bbox;
}


// Represents a 4x4 transformation matrix.
struct Matrix4x4 {
    float m[4][4];

    Matrix4x4() {
        // Initialize as identity matrix
        for (int i = 0; i < 4; ++i) {
            for (int j = 0; j < 4; ++j) {
                m[i][j] = (i == j) ? 1.0f : 0.0f;
            }
        }
    }

    // Matrix multiplication
    Matrix4x4 operator*(const Matrix4x4& other) const {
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
    Vec3f operator*(const Vec3f& v) const {
        Vec3f result;
        result.x = m[0][0] * v.x + m[0][1] * v.y + m[0][2] * v.z + m[0][3];
        result.y = m[1][0] * v.x + m[1][1] * v.y + m[1][2] * v.z + m[1][3];
        result.z = m[2][0] * v.x + m[2][1] * v.y + m[2][2] * v.z + m[2][3];
        float w = m[3][0] * v.x + m[3][1] * v.y + m[3][2] * v.z + m[3][3];
        if (w != 0.0f && w != 1.0f) { // Normalize if w is not 1 (e.g. perspective projection)
            result.x /= w;
            result.y /= w;
            result.z /= w;
        }
        return result;
    }
};

// Helper function to create a translation matrix
Matrix4x4 makeTranslationMatrix(float x, float y, float z) {
    Matrix4x4 mat;
    mat.m[0][3] = x;
    mat.m[1][3] = y;
    mat.m[2][3] = z;
    return mat;
}

// Helper function to create a scaling matrix
Matrix4x4 makeScalingMatrix(float x, float y, float z) {
    Matrix4x4 mat;
    mat.m[0][0] = x;
    mat.m[1][1] = y;
    mat.m[2][2] = z;
    return mat;
}

// Helper function to create a rotation matrix around X axis (radians)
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

// Helper function to create a rotation matrix around Y axis (radians)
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

// Helper function to create a rotation matrix around Z axis (radians)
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

// Function to normalize the mesh to a unit cube (or similar)
void normalizeMesh(STLMesh& mesh, const BoundingBox& bbox) {
    if (mesh.triangles.empty()) {
        return;
    }

    Vec3f center = {
        (bbox.min.x + bbox.max.x) / 2.0f,
        (bbox.min.y + bbox.max.y) / 2.0f,
        (bbox.min.z + bbox.max.z) / 2.0f
    };

    Vec3f size = {
        bbox.max.x - bbox.min.x,
        bbox.max.y - bbox.min.y,
        bbox.max.z - bbox.min.z
    };

    float max_dim = std::max({size.x, size.y, size.z});
    if (max_dim == 0.0f) max_dim = 1.0f; // Avoid division by zero for single point objects

    // Scale to fit within approx [-1, 1] range, and translate to origin
    Matrix4x4 transform_matrix = makeScalingMatrix(2.0f / max_dim, 2.0f / max_dim, 2.0f / max_dim) *
                                 makeTranslationMatrix(-center.x, -center.y, -center.z);

    for (auto& tri : mesh.triangles) {
        tri.v1 = transform_matrix * tri.v1;
        tri.v2 = transform_matrix * tri.v2;
        tri.v3 = transform_matrix * tri.v3;
        // Normals also need to be transformed, but without translation component.
        // For simple scaling/rotation, it's usually the inverse transpose of the model matrix,
        // but for now, we'll just re-normalize if needed or keep it simple.
        // For wireframe, normal isn't strictly necessary.
    }
}

// Placeholder for terminal rendering function
// Helper function for Bresenham's line algorithm
void drawLine(int x0, int y0, int x1, int y1, std::vector<std::string>& buffer, int width, int height, char character = '*') {
    bool steep = false;
    if (std::abs(x0 - x1) < std::abs(y0 - y1)) {
        std::swap(x0, y0);
        std::swap(x1, y1);
        steep = true;
    }
    if (x0 > x1) {
        std::swap(x0, x1);
        std::swap(y0, y1);
    }

    int dx = x1 - x0;
    int dy = y1 - y0;
    int error = std::abs(dy) * 2;
    int y = y0;
    int ystep = (y0 < y1) ? 1 : -1;

    for (int x = x0; x <= x1; ++x) {
        if (steep) {
            if (y >= 0 && y < width && x >= 0 && x < height) { // y is now x, x is now y
                buffer[x][y] = character;
            }
        } else {
            if (x >= 0 && x < width && y >= 0 && y < height) {
                buffer[y][x] = character;
            }
        }
        error -= dx * 2;
        if (error < 0) {
            y += ystep;
            error += dx * 2;
        }
    }
}

// Renders the mesh as a wireframe to the terminal.
void renderMeshToTerminal(const STLMesh& mesh) {
    // Get terminal dimensions
    winsize ws;
    if (ioctl(STDOUT_FILENO, TIOCGWINSZ, &ws) == -1) {
        ws.ws_col = 80;
        ws.ws_row = 24;
        std::cerr << "Warning: Could not get terminal size. Defaulting to 80x24." << std::endl;
    }

    int term_width = ws.ws_col;
    int term_height = ws.ws_row - 1; // Leave one line for prompt

    // Create character buffer
    std::vector<std::string> buffer(term_height, std::string(term_width, ' '));

    // Define camera/view transformation
    // Rotate 30 deg around X, 45 deg around Y for an isometric view
    const float PI = std::acos(-1.0f); // Robust definition of PI
    Matrix4x4 view_matrix = makeRotationXMatrix(-30.0f * PI / 180.0f) *
                            makeRotationYMatrix(45.0f * PI / 180.0f);

    // Projection (simple orthographic, mapping normalized [-1,1] to screen coords)
    // -1 maps to 0, 1 maps to width/height.
    auto project_to_screen = [&](const Vec3f& v) {
        // Apply view transformation
        Vec3f transformed_v = view_matrix * v;

        // Map to screen coordinates
        // transformed_v values are in [-1, 1] range after normalization
        int screen_x = static_cast<int>((transformed_v.x + 1.0f) * (term_width / 2.0f));
        int screen_y = static_cast<int>((-transformed_v.y + 1.0f) * (term_height / 2.0f)); // -Y because screen Y goes down

        return std::make_pair(screen_x, screen_y);
    };

    for (const auto& tri : mesh.triangles) {
        std::pair<int, int> p1 = project_to_screen(tri.v1);
        std::pair<int, int> p2 = project_to_screen(tri.v2);
        std::pair<int, int> p3 = project_to_screen(tri.v3);

        drawLine(p1.first, p1.second, p2.first, p2.second, buffer, term_width, term_height);
        drawLine(p2.first, p2.second, p3.first, p3.second, buffer, term_width, term_height);
        drawLine(p3.first, p3.second, p1.first, p1.second, buffer, term_width, term_height);
    }

    // Print the buffer
    for (const auto& row : buffer) {
        std::cout << row << '\n';
    }
    std::cout << "\nRendered " << mesh.triangles.size() << " triangles.\n" << std::endl;
}

// Reads a binary STL file.
bool readBinary(std::ifstream &file, STLMesh &mesh) {
  char header[80];
  file.read(header, 80);
  if (!file)
    return false;

  uint32_t num_triangles;
  file.read(reinterpret_cast<char *>(&num_triangles), sizeof(num_triangles));
  if (!file)
    return false;

  mesh.triangles.reserve(num_triangles);

  for (uint32_t i = 0; i < num_triangles; ++i) {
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

// Reads an ASCII STL file.
bool readAscii(std::ifstream &file, STLMesh &mesh) {
  std::string line, keyword;

  // Read solid name
  std::getline(file, line);
  std::stringstream ss(line);
  ss >> keyword >> mesh.name;

  while (std::getline(file, line)) {
    std::stringstream line_ss(line);
    line_ss >> keyword;
    if (keyword == "endsolid") {
      break;
    }
    if (keyword == "facet") {
      Triangle tri;
      line_ss >> keyword >> tri.normal.x >> tri.normal.y >> tri.normal.z;

      std::getline(file, line); // outer loop

      std::getline(file, line); // vertex 1
      std::stringstream(line) >> keyword >> tri.v1.x >> tri.v1.y >> tri.v1.z;

      std::getline(file, line); // vertex 2
      std::stringstream(line) >> keyword >> tri.v2.x >> tri.v2.y >> tri.v2.z;

      std::getline(file, line); // vertex 3
      std::stringstream(line) >> keyword >> tri.v3.x >> tri.v3.y >> tri.v3.z;

      std::getline(file, line); // endloop
      std::getline(file, line); // endfacet

      mesh.triangles.push_back(tri);
    }
  }
  return true;
}

bool loadStlFile(const std::string &filename, STLMesh &mesh) {
  // Open in binary mode to inspect the start
  std::ifstream file(filename, std::ios::binary);
  if (!file.is_open()) {
    std::cerr << "Error: Could not open file " << filename << std::endl;
    return false;
  }

  char solid_check[6] = {0};
  file.read(solid_check, 5);
  solid_check[5] = '\0';
  file.seekg(0, std::ios::beg); // Reset file pointer

  if (std::string(solid_check) == "solid") {
    // ASCII file
    std::cout << "Detected ASCII STL file." << std::endl;
    return readAscii(file, mesh);
  } else {
    // Binary file
    std::cout << "Detected Binary STL file." << std::endl;
    return readBinary(file, mesh);
  }
}

int main(int argc, char *argv[]) {
  if (argc != 2) {
    std::cerr << "Usage: " << argv[0] << " <path_to_stl_file>" << std::endl;
    return 1;
  }

  std::string filename = argv[1];
  STLMesh mesh;

  std::cout << "Attempting to load STL file: " << filename << std::endl;
  if (loadStlFile(filename, mesh)) {
    std::cout << "Successfully loaded STL file." << std::endl;
    std::cout << "Mesh name: " << (mesh.name.empty() ? "N/A" : mesh.name)
              << std::endl;
    std::cout << "Number of triangles: " << mesh.triangles.size() << std::endl;

    BoundingBox bbox = calculateBoundingBox(mesh);
    std::cout << "Bounding Box Min: (" << bbox.min.x << ", " << bbox.min.y << ", " << bbox.min.z << ")" << std::endl;
    std::cout << "Bounding Box Max: (" << bbox.max.x << ", " << bbox.max.y << ", " << bbox.max.z << ")" << std::endl;
    std::cout << "Bounding Box Size: (" << (bbox.max.x - bbox.min.x) << ", " << (bbox.max.y - bbox.min.y) << ", " << (bbox.max.z - bbox.min.z) << ")" << std::endl;

    // Normalize the mesh
    normalizeMesh(mesh, bbox);
    std::cout << "\nMesh normalized to origin and scaled." << std::endl;
    BoundingBox normalized_bbox = calculateBoundingBox(mesh); // Recalculate for verification
    std::cout << "Normalized Bounding Box Min: (" << normalized_bbox.min.x << ", " << normalized_bbox.min.y << ", " << normalized_bbox.min.z << ")" << std::endl;
    std::cout << "Normalized Bounding Box Max: (" << normalized_bbox.max.x << ", " << normalized_bbox.max.y << ", " << normalized_bbox.max.z << ")" << std::endl;
    std::cout << "Normalized Bounding Box Size: (" << (normalized_bbox.max.x - normalized_bbox.min.x) << ", " << (normalized_bbox.max.y - normalized_bbox.min.y) << ", " << (normalized_bbox.max.z - normalized_bbox.min.z) << ")" << std::endl;

    // Render the mesh to terminal
    renderMeshToTerminal(mesh);

    // --- Matrix Math Demonstration ---
    std::cout << "\n--- Matrix Math Demonstration ---" << std::endl;
    Matrix4x4 identity; // Default constructor creates identity
    Vec3f test_vec = {1.0f, 2.0f, 3.0f};
    Vec3f transformed_vec = identity * test_vec;
    std::cout << "Identity * (1,2,3) = (" << transformed_vec.x << "," << transformed_vec.y << "," << transformed_vec.z << ")" << std::endl;

    Matrix4x4 translate = makeTranslationMatrix(5.0f, -1.0f, 0.0f);
    transformed_vec = translate * test_vec;
    std::cout << "Translate(5,-1,0) * (1,2,3) = (" << transformed_vec.x << "," << transformed_vec.y << "," << transformed_vec.z << ")" << std::endl;
    
    Matrix4x4 scale = makeScalingMatrix(2.0f, 0.5f, 1.0f);
    transformed_vec = scale * test_vec;
    std::cout << "Scale(2,0.5,1) * (1,2,3) = (" << transformed_vec.x << "," << transformed_vec.y << "," << transformed_vec.z << ")" << std::endl;

    Matrix4x4 rotY = makeRotationYMatrix(M_PI / 2.0f); // Rotate 90 degrees around Y axis
    transformed_vec = rotY * Vec3f(1.0f, 0.0f, 0.0f); // Rotate X-axis vector
    std::cout << "RotateY(90deg) * (1,0,0) = (" << transformed_vec.x << "," << transformed_vec.y << "," << transformed_vec.z << ")" << std::endl;

  } else {
    std::cerr << "Error: Failed to load STL file." << std::endl;
    return 1;
  }
  return 0;
}
