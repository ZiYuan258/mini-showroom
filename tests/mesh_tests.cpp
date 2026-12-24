#include "geometry/Mesh.h"

#include <cmath>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <string>
#include <vector>

#ifndef SHOWROOM_ASSET_DIR
#define SHOWROOM_ASSET_DIR "D:/PBL/assets"
#endif

namespace
{

    int g_failures = 0;

    void check(bool condition, const char *name)
    {
        if (condition)
        {
            std::printf("  [PASS] %s\n", name);
        }
        else
        {
            std::printf("  [FAIL] %s\n", name);
            ++g_failures;
        }
    }

    bool nearlyEqual(float a, float b, float epsilon = 1e-4F)
    {
        return std::fabs(a - b) <= epsilon;
    }

    bool nearlyEqual(Vec3 a, Vec3 b, float epsilon = 1e-4F)
    {
        return nearlyEqual(a.x, b.x, epsilon) && nearlyEqual(a.y, b.y, epsilon) && nearlyEqual(a.z, b.z, epsilon);
    }

    std::string asset(const std::string &relative)
    {
        return std::string(SHOWROOM_ASSET_DIR) + "/" + relative;
    }

    // 把一段 OBJ 文本写到系统临时目录下的独立子目录再解析，避免污染仓库工作目录。
    std::filesystem::path scratchDir()
    {
        static const std::filesystem::path dir =
            std::filesystem::temp_directory_path() / "showroom_m5_tests";
        std::filesystem::create_directories(dir);
        return dir;
    }

    Mesh loadText(const std::string &name, const std::string &content, std::string *error = nullptr)
    {
        const std::filesystem::path path = scratchDir() / ("m5_" + name + ".obj");
        {
            std::ofstream file(path);
            file << content;
        }
        return Mesh::load(path.generic_string(), error);
    }

} // namespace

int runMeshTests()
{
    std::printf("Mesh: single triangle (v only)\n");
    {
        std::string error;
        const Mesh mesh = loadText("tri_v", "v 0 0 0\nv 1 0 0\nv 0 1 0\nf 1 2 3\n", &error);
        check(mesh.faces.size() == 1, "one face");
        check(mesh.materials.empty(), "no materials");
        const Face &f = mesh.faces[0];
        check(nearlyEqual(f.vertices[0].position, Vec3{0, 0, 0}), "v0 is (0,0,0)");
        check(nearlyEqual(f.vertices[1].position, Vec3{1, 0, 0}), "v1 is (1,0,0)");
        check(nearlyEqual(f.vertices[2].position, Vec3{0, 1, 0}), "v2 is (0,1,0)");
        check(!f.vertices[0].hasNormal && !f.vertices[0].hasTexCoord, "no normal/texcoord flags");
        check(f.materialIndex == -1, "material index -1");
    }

    std::printf("Mesh: four corner forms\n");
    {
        const std::string text =
            "v 0 0 0\nv 1 0 0\nv 0 1 0\n"
            "vt 0 0\nvt 1 0\nvt 0 1\n"
            "vn 0 0 1\n"
            "f 1 2 3\n"
            "f 1/1 2/2 3/3\n"
            "f 1//1 2//1 3//1\n"
            "f 1/1/1 2/2/1 3/3/1\n";
        std::string error;
        const Mesh mesh = loadText("corner_forms", text, &error);
        check(mesh.faces.size() == 4, "four faces");
        if (mesh.faces.size() == 4)
        {
            check(!mesh.faces[0].vertices[0].hasTexCoord && !mesh.faces[0].vertices[0].hasNormal,
                  "v form has neither");
            check(mesh.faces[1].vertices[1].hasTexCoord && !mesh.faces[1].vertices[1].hasNormal,
                  "v/vt form has texcoord only");
            check(!mesh.faces[2].vertices[2].hasTexCoord && mesh.faces[2].vertices[2].hasNormal,
                  "v//vn form has normal only");
            check(mesh.faces[3].vertices[0].hasTexCoord && mesh.faces[3].vertices[0].hasNormal,
                  "v/vt/vn form has both");
            check(nearlyEqual(mesh.faces[3].vertices[1].texCoord.x, 1.0F) && nearlyEqual(mesh.faces[3].vertices[1].normal, Vec3{0, 0, 1}),
                  "attributes line up");
        }
    }

    std::printf("Mesh: independent index tables\n");
    {
        // 位置的顺序与纹理、法向的编号顺序不同，确认三个索引互不串位。
        const std::string text =
            "v 0 0 0\nv 1 0 0\nv 0 1 0\n"
            "vt 0.25 0.5\nvt 0.75 0.5\nvt 0.25 0.75\n"
            "vn 0 0 1\n"
            "f 1/3/1 2/1/1 3/2/1\n";
        const Mesh mesh = loadText("independent", text);
        check(mesh.faces.size() == 1, "one face");
        if (!mesh.faces.empty())
        {
            const Face &f = mesh.faces[0];
            check(nearlyEqual(f.vertices[0].texCoord.x, 0.25F) && nearlyEqual(f.vertices[0].texCoord.y, 0.75F),
                  "corner 0 uses vt 3");
            check(nearlyEqual(f.vertices[1].texCoord.x, 0.25F) && nearlyEqual(f.vertices[1].texCoord.y, 0.5F),
                  "corner 1 uses vt 1");
            check(nearlyEqual(f.vertices[2].texCoord.x, 0.75F) && nearlyEqual(f.vertices[2].texCoord.y, 0.5F),
                  "corner 2 uses vt 2");
        }
    }

    std::printf("Mesh: negative (relative) indices\n");
    {
        const std::string text =
            "v 0 0 0\nv 1 0 0\nv 0 1 0\n"
            "vt 0.1 0.2\n"
            "f -3/-1 -2/-1 -1/-1\n";
        const Mesh mesh = loadText("negative", text);
        check(mesh.faces.size() == 1, "one face");
        if (!mesh.faces.empty())
        {
            check(nearlyEqual(mesh.faces[0].vertices[0].position, Vec3{0, 0, 0}),
                  "-3 resolves to first vertex");
            check(nearlyEqual(mesh.faces[0].vertices[2].position, Vec3{0, 1, 0}),
                  "-1 resolves to last vertex");
            check(nearlyEqual(mesh.faces[0].vertices[0].texCoord.x, 0.1F),
                  "-1 texcoord resolves");
        }
    }

    std::printf("Mesh: quad triangulation\n");
    {
        const std::string text =
            "v 0 0 0\nv 1 0 0\nv 1 1 0\nv 0 1 0\n"
            "f 1 2 3 4\n";
        const Mesh mesh = loadText("quad", text);
        check(mesh.faces.size() == 2, "quad becomes two triangles");
        if (mesh.faces.size() == 2)
        {
            check(nearlyEqual(mesh.faces[0].vertices[0].position, Vec3{0, 0, 0}) && nearlyEqual(mesh.faces[0].vertices[1].position, Vec3{1, 0, 0}) && nearlyEqual(mesh.faces[0].vertices[2].position, Vec3{1, 1, 0}),
                  "first fan triangle is (v0,v1,v2)");
            check(nearlyEqual(mesh.faces[1].vertices[0].position, Vec3{0, 0, 0}) && nearlyEqual(mesh.faces[1].vertices[1].position, Vec3{1, 1, 0}) && nearlyEqual(mesh.faces[1].vertices[2].position, Vec3{0, 1, 0}),
                  "second fan triangle is (v0,v2,v3)");
        }
    }

    std::printf("Mesh: comments and blank lines\n");
    {
        // OBJ 的注释是整行以 # 开头；这里验证整行注释与空行被忽略。
        const std::string text = "# comment\n\nv 0 0 0\nv 1 0 0\nv 0 1 0\n\nf 1 2 3\n";
        const Mesh mesh = loadText("comments", text);
        check(mesh.faces.size() == 1, "comments and blank lines ignored");
    }

    std::printf("Mesh: materials and MTL\n");
    {
        const std::string mtl =
            "# stub\n"
            "newmtl red_mat\n"
            "Ka 1 1 1\n"
            "Kd 1 0.2 0.1\n"
            "Ks 0.5 0.5 0.5\n"
            "Ns 64\n"
            "d 1\n"
            "map_Kd textures/red.jpg\n"
            "\n"
            "newmtl blue_mat\n"
            "Kd 0.1 0.2 1\n"
            "Ks 0.25 0.25 0.25\n"
            "Ns 32\n"
            "d 0.5\n"
            "map_Kd textures/blue.png\n";
        {
            std::ofstream file(scratchDir() / "m5_mats.mtl");
            file << mtl;
        }
        const std::string obj =
            "mtllib m5_mats.mtl\n"
            "v 0 0 0\nv 1 0 0\nv 0 1 0\n"
            "usemtl red_mat\n"
            "f 1 2 3\n"
            "usemtl blue_mat\n"
            "f 1 2 3\n"
            "f 1 2 3\n";
        std::string error;
        const Mesh mesh = loadText("mats", obj, &error);
        check(mesh.materials.size() == 2, "two materials loaded");
        check(mesh.faces.size() == 3, "three faces");
        if (mesh.materials.size() == 2 && mesh.faces.size() == 3)
        {
            const Material &red = mesh.materials[0];
            const Material &blue = mesh.materials[1];
            check(red.name == "red_mat" && blue.name == "blue_mat", "material names");
            check(nearlyEqual(red.diffuse, Vec3{1.0F, 0.2F, 0.1F}), "Kd parsed");
            check(nearlyEqual(red.specular, Vec3{0.5F, 0.5F, 0.5F}) && nearlyEqual(red.shininess, 64.0F),
                  "Ks/Ns parsed");
            check(nearlyEqual(red.opacity, 1.0F) && nearlyEqual(blue.opacity, 0.5F),
                  "opacity parsed");
            check(red.hasDiffuseMap && red.diffuseMap == "textures/red.jpg", "diffuse map raw path");
            check(red.diffuseMapPath.find("textures") != std::string::npos && red.diffuseMapPath.find("red.jpg") != std::string::npos,
                  "diffuse map resolved path");
            check(mesh.faces[0].materialIndex == 0, "first face uses red");
            check(mesh.faces[1].materialIndex == 1 && mesh.faces[2].materialIndex == 1,
                  "next faces use blue");
        }
    }

    std::printf("Mesh: missing material name\n");
    {
        const std::string text =
            "v 0 0 0\nv 1 0 0\nv 0 1 0\n"
            "usemtl nonexistent\n"
            "f 1 2 3\n";
        const Mesh mesh = loadText("missing_material", text);
        check(mesh.faces.size() == 1, "face still loads");
        check(!mesh.faces.empty() && mesh.faces[0].materialIndex == -1,
              "unknown material falls back to -1");
    }

    std::printf("Mesh: real asset counts\n");
    {
        std::string error;
        const Mesh lamp = Mesh::load(asset("models/lamp_oil.obj"), &error);
        check(lamp.faces.size() == 7208, "lamp_oil has 7208 triangles");
        check(lamp.materials.size() == 3, "lamp_oil has 3 materials");
        if (lamp.faces.size() == 7208 && lamp.materials.size() == 3)
        {
            int counts[3] = {0, 0, 0};
            for (const Face &f : lamp.faces)
            {
                if (f.materialIndex >= 0 && f.materialIndex < 3)
                {
                    ++counts[f.materialIndex];
                }
            }
            check(counts[0] == 1344 && counts[1] == 5856 && counts[2] == 8,
                  "glass 1344 / body 5856 / flame 8 triangles");
            check(lamp.materials[0].opacity == 0.5F && lamp.materials[2].opacity == 0.5F && lamp.materials[1].opacity == 1.0F,
                  "glass and flame are semi-transparent (d=0.5), body opaque");
            check(lamp.materials[0].diffuseMapPath.find("rgba.png") != std::string::npos,
                  "glass map is RGBA PNG");
        }

        const Mesh bust = Mesh::load(asset("models/central_marble_bust.obj"), &error);
        check(bust.faces.size() == 17456, "central_marble_bust has 17456 triangles");
        check(bust.materials.size() == 1 && bust.faces.front().materialIndex == 0,
              "bust has one material");
        if (!bust.faces.empty())
        {
            const Vertex &v = bust.faces.front().vertices[0];
            check(v.hasNormal && v.hasTexCoord, "bust vertices carry normal and texcoord");
        }
    }

    std::printf("Mesh: error handling\n");
    {
        std::string error;
        const Mesh missing = Mesh::load("no_such_file.obj", &error);
        check(missing.empty() && !error.empty(), "missing obj reports error");

        error.clear();
        const Mesh badIndex = loadText("bad_index", "v 0 0 0\nv 1 0 0\nv 0 1 0\nf 1 2 9\n", &error);
        check(badIndex.empty() && !error.empty(), "vertex index out of range rejected");

        error.clear();
        const Mesh badNormal = loadText("bad_normal", "v 0 0 0\nv 1 0 0\nv 0 1 0\nf 1//2 2//2 3//2\n", &error);
        check(badNormal.empty() && !error.empty(), "normal index out of range rejected");

        error.clear();
        const Mesh badCorner = loadText("bad_corner", "v 0 0 0\nv 1 0 0\nv 0 1 0\nf 1 2 x\n", &error);
        check(badCorner.empty() && !error.empty(), "non-numeric index rejected");

        error.clear();
        const Mesh twoCorners = loadText("two_corners", "v 0 0 0\nv 1 0 0\nf 1 2\n", &error);
        check(twoCorners.empty() && !error.empty(), "face with fewer than 3 corners rejected");

        error.clear();
        const Mesh noFaces = loadText("no_faces", "v 0 0 0\nv 1 0 0\nv 0 1 0\n", &error);
        check(noFaces.empty() && !error.empty(), "obj without faces rejected");
    }

    return g_failures;
}
