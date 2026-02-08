#include <iostream>
#include <vector>
#include <string>
#include <fstream>
#include <sstream>
#include <cstdint>

// Represents a 3D vector or point.
struct Vec3f {
    float x = 0.0f;
    float y = 0.0f;
    float z = 0.0f;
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

// Reads a binary STL file.
bool readBinary(std::ifstream& file, STLMesh& mesh) {
    char header[80];
    file.read(header, 80);
    if (!file) return false;

    uint32_t num_triangles;
    file.read(reinterpret_cast<char*>(&num_triangles), sizeof(num_triangles));
    if (!file) return false;

    mesh.triangles.reserve(num_triangles);

    for (uint32_t i = 0; i < num_triangles; ++i) {
        Triangle tri;
        file.read(reinterpret_cast<char*>(&tri.normal), sizeof(Vec3f));
        file.read(reinterpret_cast<char*>(&tri.v1), sizeof(Vec3f));
        file.read(reinterpret_cast<char*>(&tri.v2), sizeof(Vec3f));
        file.read(reinterpret_cast<char*>(&tri.v3), sizeof(Vec3f));
        
        uint16_t attribute_byte_count;
        file.read(reinterpret_cast<char*>(&attribute_byte_count), sizeof(attribute_byte_count));
        
        if (!file) return false;
        mesh.triangles.push_back(tri);
    }
    return true;
}

// Reads an ASCII STL file.
bool readAscii(std::ifstream& file, STLMesh& mesh) {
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


bool loadStlFile(const std::string& filename, STLMesh& mesh) {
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


int main(int argc, char* argv[]) {
    if (argc != 2) {
        std::cerr << "Usage: " << argv[0] << " <path_to_stl_file>" << std::endl;
        return 1;
    }

    std::string filename = argv[1];
    STLMesh mesh;

    std::cout << "Attempting to load STL file: " << filename << std::endl;
    if (loadStlFile(filename, mesh)) {
        std::cout << "Successfully loaded STL file." << std::endl;
        std::cout << "Mesh name: " << (mesh.name.empty() ? "N/A" : mesh.name) << std::endl;
        std::cout << "Number of triangles: " << mesh.triangles.size() << std::endl;
    } else {
        std::cerr << "Error: Failed to load STL file." << std::endl;
        return 1;
    }

    return 0;
}
