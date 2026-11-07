#include <mrmath.hpp>

#include <mrlogs.hpp>

#define GLM_ENABLE_EXPERIMENTAL
#include <glm/gtx/matrix_decompose.hpp>

namespace mr::math {

Transform::Transform(const glm::mat4 &m) {
    glm::vec3 dummy_skew;
    glm::vec4 dummy_perspective;

    if (!glm::decompose(m, scale, rot, pos, dummy_skew, dummy_perspective)) {
        MR_LOG_DUMP_ERROR("Failed to decompose matrix!", m);
        *this = Transform();
    }
}

} // namespace mr::math
