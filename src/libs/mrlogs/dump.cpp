#include <mrlogs.hpp>

#include <string>

namespace mr::logs {

void dump(Level level, const char *header, const glm::mat4 &m) {
    std::string str(header);
    str += '\n';
    for (size_t i = 0; i < 4; i++) {
        for (size_t j = 0; j < 4; j++) {
            str += std::to_string(m[j][i]);
            if (j != 3)
                str += ", ";
        }
        if (i != 3)
            str += "\n";
    }

    log(level, "%s", str.data());
}

void dump(Level level, const char *header, const glm::vec2 &v) {
    log(level, "%s\n(%f, %f)", header, v.x, v.y);
}

void dump(Level level, const char *header, const glm::vec3 &v) {
    log(level, "%s\n(%f, %f, %f)", header, v.x, v.y, v.z);
}

void dump(Level level, const char *header, const glm::vec4 &v) {
    log(level, "%s\n(%f, %f, %f, %f)", header, v.x, v.y, v.z, v.w);
}

} // namespace mr::logs
