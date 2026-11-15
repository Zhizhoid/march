#include <mrprot.hpp>

#include <mrobj.hpp>
#include <sstream>

namespace mr::prot {

void generate_code_dispatch_sdf_c_glsl(std::string &dst) {
    std::stringstream fout;

    fout << "#pragma once\n";
    fout << "#include \"common.h.glsl\"\n";

    const auto &object_types = obj::get_object_type_registry().get_object_types();

    fout << "\n";

    for (const auto &[id, type] : object_types) {
        fout << "float " << type->data.entry_point << "(vec3 p, vec4 attr0);\n";
    }

    fout << "\n";

    fout << "float dispatch_sdf(vec3 p, uint type, vec4 attr0) {\n";
    fout << "   switch (type) {\n";

    for (const auto &[id, type] : object_types) {
        fout << "   case " << (MR_OBJECT_TYPE_COUNT + id) << ":\n";
        fout << "       return " << type->data.entry_point << "(p, attr0);\n";
    }

    fout << "    default:\n";
    fout << "        return INF;\n";
    fout << "   }\n";
    fout << "}\n";

    fout << "\n";

    for (const auto &[id, type] : object_types) {
        fout << type->data.code << "\n";
    }

    dst = fout.str();
}

} // namespace mr::prot
