#include "geometry/Mesh.h"

#include <cctype>
#include <cstddef>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <unordered_map>

namespace
{

    /**
     * 去除字符串两端的空白字符
     * @param text 输入的需要处理的字符串
     * @return 返回去除两端空白字符后的字符串
     */
    std::string trim(const std::string &text)
    {
        // 定义并初始化开始位置为0
        std::size_t begin = 0;
        // 从字符串开头开始遍历，跳过所有空白字符
        while (begin < text.size() && std::isspace(static_cast<unsigned char>(text[begin])) != 0)
        {
            ++begin;
        }
        // 定义结束位置为字符串长度
        std::size_t end = text.size();
        // 从字符串末尾开始向前遍历，跳过所有空白字符
        while (end > begin && std::isspace(static_cast<unsigned char>(text[end - 1])) != 0)
        {
            --end;
        }
        // 返回去除两端空白字符后的子字符串
        return text.substr(begin, end - begin);
    }

    /**
     * 将输入的字符串按空白字符分割成多个子字符串
     * @param line 要分割的字符串
     * @return 分割后的字符串向量
     */
    std::vector<std::string> splitWhitespace(const std::string &line)
    {
        // 使用字符串流处理输入字符串
        std::istringstream stream(line);
        // 用于存储分割后的字符串向量
        std::vector<std::string> tokens;
        // 临时存储每个分割出的字符串
        std::string token;
        // 从字符串流中读取单词，直到流为空
        while (stream >> token)
        {
            // 将分割出的单词添加到向量中
            tokens.push_back(token);
        }
        // 返回分割后的字符串向量
        return tokens;
    }

    // 把 OBJ 的索引（1 起算；负数表示从表尾往前数）换成 0 起算的下标。
    // 返回 false 表示越界或格式非法。
    bool resolveIndex(int raw, std::size_t count, std::size_t &out)
    {
        if (raw > 0)
        {
            if (static_cast<std::size_t>(raw) > count)
            {
                return false;
            }
            out = static_cast<std::size_t>(raw - 1);
            return true;
        }
        if (raw < 0)
        {
            const int index = static_cast<int>(count) + raw;
            if (index < 0)
            {
                return false;
            }
            out = static_cast<std::size_t>(index);
            return true;
        }
        return false;
    }

    // 一个角三个索引：v/vt/vn
    struct CornerRef
    {
        int v = 0;
        int vt = 0;
        int vn = 0;
    };

    // 解析面里的一个角：v、v/vt、v//vn、v/vt/vn 四种写法。
    bool parseCorner(const std::string &token, CornerRef &corner)
    {
        const std::size_t firstSlash = token.find('/');
        if (firstSlash == std::string::npos)
        {
            corner.v = std::atoi(token.c_str());
            return corner.v != 0;
        }

        const std::string vPart = token.substr(0, firstSlash);
        if (vPart.empty())
        {
            return false;
        }
        corner.v = std::atoi(vPart.c_str());

        const std::size_t secondSlash = token.find('/', firstSlash + 1);
        if (secondSlash == std::string::npos)
        {
            const std::string vtPart = token.substr(firstSlash + 1);
            corner.vt = vtPart.empty() ? 0 : std::atoi(vtPart.c_str());
            return corner.v != 0;
        }

        const std::string vtPart = token.substr(firstSlash + 1, secondSlash - firstSlash - 1);
        const std::string vnPart = token.substr(secondSlash + 1);
        corner.vt = vtPart.empty() ? 0 : std::atoi(vtPart.c_str());
        corner.vn = vnPart.empty() ? 0 : std::atoi(vnPart.c_str());
        return corner.v != 0;
    }

    // 加载mtl文件
    bool loadMtl(const std::filesystem::path &mtlPath, std::vector<Material> &materials, std::string *error)
    {
        std::ifstream file(mtlPath);
        if (!file)
        {
            if (error != nullptr)
            {
                *error = "cannot open material file: " + mtlPath.generic_string();
            }
            return false;
        }

        const std::filesystem::path baseDir = mtlPath.parent_path();
        std::string line;
        while (std::getline(file, line))
        {
            const std::string text = trim(line);
            if (text.empty() || text[0] == '#')
            {
                continue;
            }
            const std::string keyword = text.substr(0, text.find_first_of(" \t"));
            const std::string rest = trim(text.substr(keyword.size()));

            if (keyword == "newmtl")
            {
                Material material;
                material.name = rest;
                materials.push_back(material);
                continue;
            }
            if (materials.empty())
            {
                continue;
            }
            Material &material = materials.back();

            if (keyword == "Kd" || keyword == "Ks")
            {
                std::istringstream stream(rest);
                float r = 1.0F;
                float g = 1.0F;
                float b = 1.0F;
                if (stream >> r >> g >> b)
                {
                    (keyword == "Kd" ? material.diffuse : material.specular) = Vec3{r, g, b};
                }
            }
            else if (keyword == "Ns")
            {
                material.shininess = static_cast<float>(std::atof(rest.c_str()));
            }
            else if (keyword == "d")
            {
                material.opacity = static_cast<float>(std::atof(rest.c_str()));
            }
            else if (keyword == "map_Kd")
            {
                material.diffuseMap = rest;
                material.hasDiffuseMap = !rest.empty();
                if (material.hasDiffuseMap)
                {
                    material.diffuseMapPath = (baseDir / rest).lexically_normal().generic_string();
                }
            }
        }
        return true;
    }

} // namespace

Mesh Mesh::load(const std::string &objPath, std::string *error)
{
    Mesh mesh;

    std::ifstream file(objPath);
    if (!file)
    {
        if (error != nullptr)
        {
            *error = "cannot open obj file: " + objPath;
        }
        return mesh;
    }

    const std::filesystem::path baseDir = std::filesystem::path(objPath).parent_path();

    std::vector<Vec3> positions;
    std::vector<Vec2> texCoords;
    std::vector<Vec3> normals;

    std::unordered_map<std::string, int> materialByName;
    int currentMaterial = -1;

    std::string line;
    int lineNumber = 0;
    while (std::getline(file, line))
    {
        ++lineNumber;
        const std::string text = trim(line);
        if (text.empty() || text[0] == '#')
        {
            continue;
        }
        const std::string keyword = text.substr(0, text.find_first_of(" \t"));
        const std::string rest = trim(text.substr(keyword.size()));

        if (keyword == "v")
        {
            std::istringstream stream(rest);
            Vec3 p;
            if (!(stream >> p.x >> p.y >> p.z))
            {
                if (error != nullptr)
                {
                    *error = "bad vertex at line " + std::to_string(lineNumber);
                }
                return {};
            }
            positions.push_back(p);
        }
        else if (keyword == "vt")
        {
            std::istringstream stream(rest);
            Vec2 uv;
            if (!(stream >> uv.x >> uv.y))
            {
                if (error != nullptr)
                {
                    *error = "bad texcoord at line " + std::to_string(lineNumber);
                }
                return {};
            }
            texCoords.push_back(uv);
        }
        else if (keyword == "vn")
        {
            std::istringstream stream(rest);
            Vec3 n;
            if (!(stream >> n.x >> n.y >> n.z))
            {
                if (error != nullptr)
                {
                    *error = "bad normal at line " + std::to_string(lineNumber);
                }
                return {};
            }
            normals.push_back(n);
        }
        else if (keyword == "mtllib")
        {
            for (const std::string &name : splitWhitespace(rest))
            {
                const std::filesystem::path mtlPath = (baseDir / name).lexically_normal();
                const std::size_t before = mesh.materials.size();
                if (!loadMtl(mtlPath, mesh.materials, error))
                {
                    return {};
                }
                for (std::size_t i = before; i < mesh.materials.size(); ++i)
                {
                    materialByName[mesh.materials[i].name] = static_cast<int>(i);
                }
            }
        }
        else if (keyword == "usemtl")
        {
            const auto it = materialByName.find(rest);
            currentMaterial = (it != materialByName.end()) ? it->second : -1;
        }
        else if (keyword == "f")
        {
            const std::vector<std::string> tokens = splitWhitespace(rest);
            if (tokens.size() < 3)
            {
                if (error != nullptr)
                {
                    *error = "face with fewer than 3 corners at line " + std::to_string(lineNumber);
                }
                return {};
            }

            std::vector<Vertex> polygon;
            polygon.reserve(tokens.size());
            for (const std::string &token : tokens)
            {
                CornerRef corner;
                if (!parseCorner(token, corner))
                {
                    if (error != nullptr)
                    {
                        *error = "bad face corner at line " + std::to_string(lineNumber);
                    }
                    return {};
                }

                std::size_t vi = 0;
                if (!resolveIndex(corner.v, positions.size(), vi))
                {
                    if (error != nullptr)
                    {
                        *error = "vertex index out of range at line " + std::to_string(lineNumber);
                    }
                    return {};
                }
                Vertex vertex;
                vertex.position = positions[vi];

                if (corner.vn != 0)
                {
                    std::size_t ni = 0;
                    if (!resolveIndex(corner.vn, normals.size(), ni))
                    {
                        if (error != nullptr)
                        {
                            *error = "normal index out of range at line " + std::to_string(lineNumber);
                        }
                        return {};
                    }
                    vertex.normal = normals[ni];
                    vertex.hasNormal = true;
                }

                if (corner.vt != 0)
                {
                    std::size_t ti = 0;
                    if (!resolveIndex(corner.vt, texCoords.size(), ti))
                    {
                        if (error != nullptr)
                        {
                            *error = "texcoord index out of range at line " + std::to_string(lineNumber);
                        }
                        return {};
                    }
                    vertex.texCoord = texCoords[ti];
                    vertex.hasTexCoord = true;
                }

                polygon.push_back(vertex);
            }

            // 三角形直接存；四边形/多边形按扇形 (v0, vi, vi+1) 三角化。
            for (std::size_t i = 1; i + 1 < polygon.size(); ++i)
            {
                Face face;
                face.vertices[0] = polygon[0];
                face.vertices[1] = polygon[i];
                face.vertices[2] = polygon[i + 1];
                face.materialIndex = currentMaterial;
                mesh.faces.push_back(face);
            }
        }
    }

    if (mesh.faces.empty())
    {
        if (error != nullptr)
        {
            *error = "obj contains no faces";
        }
        return {};
    }
    return mesh;
}
