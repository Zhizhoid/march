#include <mrprot.hpp>

#include <mrobj.hpp>
#include <sstream>

namespace mr::prot {

void generate_code_dispatch_sdf_c_glsl(std::string &dst) {
    std::stringstream fout;

    fout << "#pragma once\n";
    fout << "#include \"common.h.glsl\"\n";

    const auto &shapes = obj::get_shape_registry().get_shapes();

    fout << "\n";

    for (const auto &[id, shape] : shapes) {
        fout << "float " << shape->data.entry_point << "(vec3 p, vec4 attr0);\n";
    }

    fout << "\n";

    fout << "float dispatch_sdf(vec3 p, uint type, vec4 attr0) {\n";
    fout << "   switch (type) {\n";

    for (const auto &[id, shape] : shapes) {
        fout << "   case " << (MR_OBJECT_TYPE_COUNT + id) << ":\n";
        fout << "       return " << shape->data.entry_point << "(p, attr0);\n";
    }

    fout << "    default:\n";
    fout << "        return INF;\n";
    fout << "   }\n";
    fout << "}\n";

    fout << "\n";

    for (const auto &[id, shape] : shapes) {
        fout << shape->data.code << "\n";
    }

    dst = fout.str();
}

} // namespace mr::prot
