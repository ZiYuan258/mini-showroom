#include "scene/Scene.h"

#include <utility>

Mat4 Camera::viewMatrix() const
{
    return Mat4::lookAt(eye, target, up);
}

Mat4 Camera::projectionMatrix() const
{
    return Mat4::perspective(fovYRadians, aspect, nearZ, farZ);
}

void Camera::setAspectFromSize(int width, int height)
{
    if (width > 0 && height > 0)
    {
        aspect = static_cast<float>(width) / static_cast<float>(height);
    }
}

std::size_t Scene::addMesh(Mesh mesh)
{
    meshes.push_back(std::move(mesh));
    return meshes.size() - 1;
}

std::size_t Scene::addInstance(MeshInstance instance)
{
    instances.push_back(std::move(instance));
    return instances.size() - 1;
}

const Mesh *Scene::mesh(std::size_t index) const
{
    return index < meshes.size() ? &meshes[index] : nullptr;
}

Mesh *Scene::mesh(std::size_t index)
{
    return index < meshes.size() ? &meshes[index] : nullptr;
}

const MeshInstance *Scene::instance(std::size_t index) const
{
    return index < instances.size() ? &instances[index] : nullptr;
}

MeshInstance *Scene::instance(std::size_t index)
{
    return index < instances.size() ? &instances[index] : nullptr;
}

int Scene::findInstance(const std::string &name) const
{
    for (std::size_t i = 0; i < instances.size(); ++i)
    {
        if (instances[i].name == name)
        {
            return static_cast<int>(i);
        }
    }
    return -1;
}

std::size_t Scene::totalTriangles() const
{
    std::size_t total = 0;
    for (const MeshInstance &inst : instances)
    {
        if (!inst.visible)
        {
            continue;
        }
        if (const Mesh *m = mesh(inst.meshIndex))
        {
            total += m->faces.size();
        }
    }
    return total;
}

void Scene::clear()
{
    *this = Scene{};
}
