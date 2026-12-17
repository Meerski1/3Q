#pragma once
// Tiny 3D camera for 3Q's 3D views: orbit (yaw/pitch), zoom, perspective projection,
// and screen-to-world rays so you can grab things in 3D with the mouse.

#include <juce_graphics/juce_graphics.h>

struct Vec3
{
    float x = 0, y = 0, z = 0;
    Vec3 operator+ (Vec3 o) const { return { x + o.x, y + o.y, z + o.z }; }
    Vec3 operator- (Vec3 o) const { return { x - o.x, y - o.y, z - o.z }; }
    Vec3 operator* (float s) const { return { x * s, y * s, z * s }; }
};

struct Camera3D
{
    float yaw = 0.0f, pitch = 0.4f, zoom = 1.0f, distance = 4.0f;
    juce::Rectangle<float> viewport;

    // World -> camera space. Positive pitch looks down from above.
    Vec3 toView (Vec3 p) const
    {
        const float cy = std::cos (yaw), sy = std::sin (yaw);
        const float x1 = cy * p.x + sy * p.z;
        const float z1 = -sy * p.x + cy * p.z;
        const float cp = std::cos (pitch), sp = std::sin (pitch);
        return { x1, cp * p.y + sp * z1, -sp * p.y + cp * z1 };
    }

    Vec3 fromView (Vec3 v) const
    {
        const float cp = std::cos (pitch), sp = std::sin (pitch);
        const float y1 = cp * v.y - sp * v.z;
        const float z1 = sp * v.y + cp * v.z;
        const float cy = std::cos (yaw), sy = std::sin (yaw);
        return { cy * v.x - sy * z1, y1, sy * v.x + cy * z1 };
    }

    // Fills the view: limited by width or height, whichever runs out first
    float focal() const { return juce::jmin (viewport.getWidth() * 0.9f, viewport.getHeight() * 1.9f) * zoom; }

    // Depth (distance in front of the camera) of a world point; bigger = further away
    float depth (Vec3 p) const { return toView (p).z + distance; }

    juce::Point<float> project (Vec3 p) const
    {
        const auto v = toView (p);
        const float zc = juce::jmax (0.05f, v.z + distance);
        const float f = focal();
        return { viewport.getCentreX() + f * v.x / zc, viewport.getCentreY() - f * v.y / zc };
    }

    // On-screen size of a world-space length at point p
    float scaleAt (Vec3 p) const { return focal() / juce::jmax (0.05f, depth (p)); }

    // Mouse ray hits the plane where (axis == 1 ? y : z) == value
    bool rayToPlane (juce::Point<float> s, int axis, float value, Vec3& hit) const
    {
        const float f = focal();
        const Vec3 o = fromView ({ 0.0f, 0.0f, -distance });
        const Vec3 d = fromView ({ (s.x - viewport.getCentreX()) / f, -(s.y - viewport.getCentreY()) / f, 1.0f });
        const float oc = axis == 1 ? o.y : o.z;
        const float dc = axis == 1 ? d.y : d.z;
        if (std::abs (dc) < 1.0e-5f)
            return false;
        const float t = (value - oc) / dc;
        if (t <= 0.0f)
            return false;
        hit = o + d * t;
        return true;
    }
};
