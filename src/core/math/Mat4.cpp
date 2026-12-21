#include <core/math/Mat4.h>

Mat4 Mat4::identity()
{
    return Mat4{};
}

Mat4 Mat4::translation(Vec3 t)
{
    Mat4 result;
    result.m[12] = t.x;
    result.m[13] = t.y;
    result.m[14] = t.z;
    return result;
}

Mat4 Mat4::scaling(Vec3 s)
{
    Mat4 result;
    result.m[0] = s.x;
    result.m[5] = s.y;
    result.m[10] = s.z;
    return result;
}

Mat4 Mat4::rotationX(float radians)
{
    const float c = std::cos(radians);
    const float s = std::sin(radians);
    Mat4 result;
    result.m[5] = c;
    result.m[6] = s;
    result.m[9] = -s;
    result.m[10] = c;
    return result;
}

Mat4 Mat4::rotationY(float radians)
{
    const float c = std::cos(radians);
    const float s = std::sin(radians);
    Mat4 result;
    result.m[0] = c;
    result.m[2] = -s;
    result.m[8] = s;
    result.m[10] = c;
    return result;
}

Mat4 Mat4::rotationZ(float radians)
{
    const float c = std::cos(radians);
    const float s = std::sin(radians);
    Mat4 result;
    result.m[0] = c;
    result.m[1] = s;
    result.m[4] = -s;
    result.m[5] = c;
    return result;
}

Mat4 Mat4::lookAt(Vec3 eye, Vec3 target, Vec3 up)
{
    const Vec3 f = normalize(eye - target);
    const Vec3 l = normalize(cross(up, f));
    const Vec3 u = cross(f, l);

    Mat4 result;
    result.m[0] = l.x;
    result.m[4] = l.y;
    result.m[8] = l.z;
    result.m[12] = -dot(l, eye);
    result.m[1] = u.x;
    result.m[5] = u.y;
    result.m[9] = u.z;
    result.m[13] = -dot(u, eye);
    result.m[2] = f.x;
    result.m[6] = f.y;
    result.m[10] = f.z;
    result.m[14] = -dot(f, eye);

    return result;
}

Mat4 Mat4::perspective(float fovYRadians, float aspect, float nearZ, float farZ)
{
    const float t = nearZ * (std::tan(fovYRadians * 0.5f));
    const float r = t * aspect;

    // 对称视锥：r = -l,t = -b
    Mat4 result;
    result.m[0] = nearZ / r;
    result.m[5] = nearZ / t;
    result.m[10] = -(farZ + nearZ) / (farZ - nearZ);
    result.m[14] = -2 * (farZ * nearZ) / (farZ - nearZ);
    result.m[11] = -1.0f;
    result.m[15] = 0.0f;

    return result;
}

Mat4 operator*(const Mat4 &a, const Mat4 &b)
{
    Mat4 result;
    for (int col = 0; col < 4; ++col)
    {
        for (int row = 0; row < 4; ++row)
        {
            float sum = 0.0f;
            for (int k = 0; k < 4; ++k)
            {
                sum += (a.m[k * 4 + row] * b.m[col * 4 + k]);
            }
            result.m[col * 4 + row] = sum;
        }
    }
    return result;
}

Vec4 transform(const Mat4 &matrix, Vec4 v)
{
    return {matrix.m[0] * v.x + matrix.m[4] * v.y + matrix.m[8] * v.z + matrix.m[12] * v.w,
            matrix.m[1] * v.x + matrix.m[5] * v.y + matrix.m[9] * v.z + matrix.m[13] * v.w,
            matrix.m[2] * v.x + matrix.m[6] * v.y + matrix.m[10] * v.z + matrix.m[14] * v.w,
            matrix.m[3] * v.x + matrix.m[7] * v.y + matrix.m[11] * v.z + matrix.m[15] * v.w};
}

Vec4 transformPoint(const Mat4 &matrix, Vec3 p)
{
    return transform(matrix, {p.x, p.y, p.z, 1.0F});
}

Vec3 transformDirection(const Mat4 &matrix, Vec3 d)
{
    const Vec4 r = transform(matrix, {d.x, d.y, d.z, 0.0F});
    return {r.x, r.y, r.z};
}
