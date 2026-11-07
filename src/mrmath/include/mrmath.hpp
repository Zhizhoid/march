#pragma once

#include <glm/glm.hpp>
#include <glm/gtc/quaternion.hpp>

namespace mr::math {

struct UniformTransform;

struct Transform {
    glm::vec3 pos;
    glm::quat rot; /* the identity rotation means looking towards -Z */
    glm::vec3 scale;

    constexpr Transform(glm::vec3 pos, glm::quat rot, glm::vec3 scale) : pos(pos), rot(rot), scale(scale) {}
    constexpr Transform() : pos(0, 0, 0), rot(glm::identity<glm::quat>()), scale(1, 1, 1) {}

    explicit Transform(const UniformTransform &ut);
    explicit Transform(const glm::mat4 &m);

    glm::mat4 to_mat4();
};

struct UniformTransform {
    glm::vec3 pos;
    glm::quat rot; /* the identity rotation means looking towards -Z */
    float scale;

    constexpr UniformTransform(glm::vec3 pos, glm::quat rot, float scale) : pos(pos), rot(rot), scale(scale) {}
    constexpr UniformTransform() : pos(0, 0, 0), rot(glm::identity<glm::quat>()), scale(1) {}

    explicit UniformTransform(const Transform &t); /* assumes uniform scaling */
    explicit UniformTransform(const glm::mat4 &m); /* assumes uniform scaling */

    glm::mat4 to_mat4();
};

} // namespace mr::math
