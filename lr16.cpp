#include <iostream>
#include <vector>
#include <string>
#include <fstream>
#include <sstream>
#include <map>
#include <algorithm>
#include <tuple>
#include <cmath>
#include <cfloat>

using namespace std;

struct Color {
    double r, g, b;
};

struct Vec3 {
    double x, y, z;
};

struct Point2D {
    int x, y;
    double depth;
};

struct Face {
    vector<int> vertex_indices;
    Color color;
    string matName;
    double avg_z;
};

class ModelViewer {
    vector<Vec3> vertices;
    vector<Face> faces;
    map<string, Color> materials;
    vector<unsigned char> framebuffer;
    string mtlLibName;
    int width, height;

public:
    ModelViewer(int w, int h) : width(w), height(h) {
        framebuffer.resize(w * h * 3, 255);
    }

    void loadMtl(const string& filename) {
        ifstream file(filename);
        if (!file.is_open()) return;

        string line, keyword, currentMtl;
        while (getline(file, line)) {
            stringstream ss(line);
            ss >> keyword;
            if (keyword == "newmtl") {
                ss >> currentMtl;
                materials[currentMtl] = { 1.0, 1.0, 1.0 };
            }
            else if (keyword == "Kd") {
                double r, g, b;
                ss >> r >> g >> b;
                if (!currentMtl.empty()) {
                    materials[currentMtl] = { r, g, b };
                }
            }
        }
    }

    void centerModel() {
        if (vertices.empty()) return;

        double minX = DBL_MAX, maxX = -DBL_MAX;
        double minY = DBL_MAX, maxY = -DBL_MAX;
        double minZ = DBL_MAX, maxZ = -DBL_MAX;

        for (const auto& v : vertices) {
            if (v.x < minX) minX = v.x;
            if (v.x > maxX) maxX = v.x;
            if (v.y < minY) minY = v.y;
            if (v.y > maxY) maxY = v.y;
            if (v.z < minZ) minZ = v.z;
            if (v.z > maxZ) maxZ = v.z;
        }

        double centerX = (minX + maxX) / 2.0;
        double centerY = (minY + maxY) / 2.0;
        double centerZ = (minZ + maxZ) / 2.0;

        for (auto& v : vertices) {
            v.x -= centerX;
            v.y -= centerY;
            v.z -= centerZ;
        }
    }

    void loadObj(const string& filename) {
        ifstream file(filename);
        if (!file.is_open()) {
            cout << "Error: Could not open " << filename << endl;
            return;
        }

        string line, keyword;
        Color currentColor = { 0.5, 0.5, 0.5 };
        string currentMatName = "Default";

        while (getline(file, line)) {
            if (line.empty() || line[0] == '#') continue;
            stringstream ss(line);
            ss >> keyword;

            if (keyword == "mtllib") {
                ss >> mtlLibName;
                loadMtl(mtlLibName);
            }
            else if (keyword == "usemtl") {
                ss >> currentMatName;
                if (materials.count(currentMatName)) {
                    currentColor = materials[currentMatName];
                }
            }
            else if (keyword == "v") {
                double x, y, z;
                ss >> x >> y >> z;
                vertices.push_back({ x, y, z });
            }
            else if (keyword == "f") {
                Face face;
                face.color = currentColor;
                face.matName = currentMatName;
                string vData;
                while (ss >> vData) {
                    int idx = stoi(vData.substr(0, vData.find('/'))) - 1;
                    face.vertex_indices.push_back(idx);
                }
                faces.push_back(face);
            }
        }

        centerModel();
        cout << "Loaded OBJ: " << filename << endl;
    }

    void setPixel(int x, int y, Color c) {
        if (x < 0 || x >= width || y < 0 || y >= height) return;
        int idx = (y * width + x) * 3;
        framebuffer[idx] = (unsigned char)(c.r * 255);
        framebuffer[idx + 1] = (unsigned char)(c.g * 255);
        framebuffer[idx + 2] = (unsigned char)(c.b * 255);
    }

    void drawTriangle(Point2D p0, Point2D p1, Point2D p2, Color c) {
        int minX = max(0, min({ p0.x, p1.x, p2.x }));
        int minY = max(0, min({ p0.y, p1.y, p2.y }));
        int maxX = min(width - 1, max({ p0.x, p1.x, p2.x }));
        int maxY = min(height - 1, max({ p0.y, p1.y, p2.y }));

        auto edge = [](Point2D a, Point2D b, Point2D p) {
            return (p.x - a.x) * (b.y - a.y) - (p.y - a.y) * (b.x - a.x);
            };

        for (int y = minY; y <= maxY; y++) {
            for (int x = minX; x <= maxX; x++) {
                Point2D p = { x, y, 0 };
                if (edge(p1, p2, p) >= 0 && edge(p2, p0, p) >= 0 && edge(p0, p1, p) >= 0) {
                    setPixel(x, y, c);
                }
            }
        }
    }

    void renderAndSave(const string& filename) {
        fill(framebuffer.begin(), framebuffer.end(), 255);

        vector<Point2D> projVerts;
        double scale = 3.5;

        for (const auto& v : vertices) {
            double angX = 30.0 * 3.14159 / 180.0;
            double angY = 45.0 * 3.14159 / 180.0;

            double x1 = v.x * cos(angY) - v.z * sin(angY);
            double z1 = v.x * sin(angY) + v.z * cos(angY);

            double y2 = v.y * cos(angX) - z1 * sin(angX);
            double z2 = v.y * sin(angX) + z1 * cos(angX);

            int px = width / 2 + (int)(x1 * scale);
            int py = height / 2 - (int)(y2 * scale);
            projVerts.push_back({ px, py, z2 });
        }

        vector<Face> sortedFaces = faces;
        for (auto& face : sortedFaces) {
            double zSum = 0;
            for (int idx : face.vertex_indices) {
                zSum += projVerts[idx].depth;
            }
            face.avg_z = zSum / face.vertex_indices.size();
        }

        sort(sortedFaces.begin(), sortedFaces.end(), [](const Face& a, const Face& b) {
            return a.avg_z < b.avg_z;
            });

        for (const auto& face : sortedFaces) {
            if (face.vertex_indices.size() >= 3) {
                for (size_t i = 1; i < face.vertex_indices.size() - 1; ++i) {
                    drawTriangle(
                        projVerts[face.vertex_indices[0]],
                        projVerts[face.vertex_indices[i]],
                        projVerts[face.vertex_indices[i + 1]],
                        face.color
                    );
                }
            }
        }

        ofstream file(filename);
        file << "P3\n" << width << " " << height << "\n255\n";
        for (size_t i = 0; i < framebuffer.size(); i += 3) {
            file << (int)framebuffer[i] << " " << (int)framebuffer[i + 1] << " " << (int)framebuffer[i + 2] << "\n";
        }
        cout << "Rendered image saved: " << filename << endl;
    }
};

int main() {
    ModelViewer viewer(800, 600);
    viewer.loadObj("cylinder.obj");
    viewer.renderAndSave("result.ppm");
    return 0;
}