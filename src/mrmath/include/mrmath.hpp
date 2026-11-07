#pragma once

#include <glm/glm.hpp>
#include <glm/gtc/quaternion.hpp>

namespace mr::math {

struct Transform {
    glm::vec3 pos;
    glm::quat rot; /* the (0, 0, 0) rotation means looking towards -Z */
    glm::vec3 scale;

    constexpr Transform(glm::vec3 pos, glm::quat rot, glm::vec3 scale) : pos(pos), rot(rot), scale(scale) {}
    constexpr Transform() : pos(0, 0, 0), rot(glm::identity<glm::quat>()), scale(1, 1, 1) {}

    explicit Transform(const glm::mat4 &m);

    constexpr glm::mat4 to_mat4() {
        glm::mat4 m = glm::identity<glm::mat4>();

        m = glm::translate(m, pos);
        m = m * glm::mat4_cast(rot);
        m = glm::scale(m, scale);

        return m;
    }
};

} // namespace mr::math
