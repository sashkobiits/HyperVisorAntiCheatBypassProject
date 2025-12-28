#pragma once

struct Vector3 {
    float x, y, z;
};

struct Vector4 {
    float x, y, z, w;
};

struct Vector2 {
    float x, y;
};

// 4x4 Matrix (Row Major)
struct Matrix4x4 {
    float m[4][4];
};

// Basic Vector Math
inline float Dot(Vector3 a, Vector3 b) {
    return a.x * b.x + a.y * b.y + a.z * b.z;
}

inline Vector3 Subtract(Vector3 a, Vector3 b) {
    return { a.x - b.x, a.y - b.y, a.z - b.z };
}

// World To Screen Transformation
// Converts a 3D point in the world to a 2D point on your 1920x1080 screen
inline bool WorldToScreen(Vector3 pos, Vector2& screen, Matrix4x4 viewMatrix, int screenWidth, int screenHeight) {
    // 1. Multiply Vector by Matrix (Projection)
    // Clip coords
    float clipCoordsW = pos.x * viewMatrix.m[0][3] + pos.y * viewMatrix.m[1][3] + pos.z * viewMatrix.m[2][3] + viewMatrix.m[3][3];

    // If w < 0.1, the object is behind the camera
    if (clipCoordsW < 0.1f) return false;

    float clipCoordsX = pos.x * viewMatrix.m[0][0] + pos.y * viewMatrix.m[1][0] + pos.z * viewMatrix.m[2][0] + viewMatrix.m[3][0];
    float clipCoordsY = pos.x * viewMatrix.m[0][1] + pos.y * viewMatrix.m[1][1] + pos.z * viewMatrix.m[2][1] + viewMatrix.m[3][1];

    // 2. Perspective Division (NDC - Normalized Device Coordinates)
    Vector2 NDC;
    NDC.x = clipCoordsX / clipCoordsW;
    NDC.y = clipCoordsY / clipCoordsW;

    // 3. Transform to Screen Coordinates
    screen.x = (screenWidth / 2.0f * NDC.x) + (NDC.x + screenWidth / 2.0f);
    screen.y = -(screenHeight / 2.0f * NDC.y) + (NDC.y + screenHeight / 2.0f);

    return true;
}

// Simple Bare Metal Math (Taylor Series)
// Range: -PI to PI approx
#define PI 3.1415926535f
inline float Sin(float x) {
    // Normalize to -PI..PI (Simple loop for prototype)
    while (x > PI) x -= 2 * PI;
    while (x < -PI) x += 2 * PI;
    
    float res = x;
    float term = x;
    for (int i = 1; i < 6; i++) {
        term *= -x * x / ((2 * i) * (2 * i + 1));
        res += term;
    }
    return res;
}

inline float Cos(float x) {
    return Sin(x + PI / 2.0f);
}