#include <mrobj.hpp>

#include <cassert>
#include <format>
#include <mrlogs.hpp>

using namespace glm;

namespace mr::obj {

void ShapeRegistry::init() {
    next_shape_id = 0;
    default_shape_id = SHAPE_ID_NULL;
}

void ShapeRegistry::deinit() {
    for (auto &[_, pshape] : map_id_shape) {
        delete pshape;
    }

    map_id_shape.clear();
    map_key_shape.clear();
}

ShapeId ShapeRegistry::allocate_shape() {
    Shape *pshape = new Shape;
    ShapeId shape_id = next_shape_id++;

    pshape->id = shape_id;

    assert(!map_id_shape.contains(shape_id));
    map_id_shape[shape_id] = pshape;

    return shape_id;
}

ShapeId ShapeRegistry::add_shape(const ShapeData &data, std::string &error) {
    if (map_key_shape.contains(data.key)) {
        error = std::format("Shape key \"{}\" already exists", data.key);
        return SHAPE_ID_NULL;
    }

    ShapeId shape_id = allocate_shape();
    Shape *pshape = map_id_shape[shape_id];

    pshape->data = data;
    map_key_shape[data.key] = pshape;

    return shape_id;
}

void ShapeRegistry::delete_shape(ShapeId shape_id) {
    assert(map_id_shape.contains(shape_id));

    if (shape_id == default_shape_id) {
        MR_LOG_DEBUG("Deleting default shape (shape_id=" MR_OBJ_FS_SHAPE_ID ")", shape_id);
        default_shape_id = SHAPE_ID_NULL;
    }

    Shape *pshape = map_id_shape[shape_id];
    map_key_shape.erase(pshape->data.key);

    delete map_id_shape[shape_id];
    map_id_shape.erase(shape_id);
}

Shape &ShapeRegistry::get_shape(ShapeId shape_id) {
    return *map_id_shape[shape_id];
}

bool ShapeRegistry::is_shape_id_valid(ShapeId shape_id) {
    return map_id_shape.contains(shape_id);
}

void ShapeRegistry::set_default_shape(ShapeId shape_id) {
    default_shape_id = shape_id;
}

ShapeId ShapeRegistry::get_default_shape() {
    return default_shape_id;
}

const ShapeRegistry::MapIdShape &ShapeRegistry::get_shapes() {
    return map_id_shape;
}

const ShapeRegistry::MapKeyShape &ShapeRegistry::get_map_key_shape() {
    return map_key_shape;
}

Shape *ShapeRegistry::try_get_shape_by_key(const std::string &key) {
    if (!map_key_shape.contains(key))
        return NULL;

    return map_key_shape[key];
}

/* ShapeSet */

ShapeId ShapeSet::add(ShapeRegistry &reg, const ShapeData &shape_data, std::string &error) {
    ShapeId shape_id = reg.add_shape(shape_data, error);

    if (shape_id == SHAPE_ID_NULL)
        return SHAPE_ID_NULL;

    shape_ids.push_back(shape_id);

    return shape_id;
}

void ShapeSet::remove_all(ShapeRegistry &reg) {
    for (ShapeId shape_id : shape_ids) {
        if (!reg.get_shapes().contains(shape_id)) {
            MR_LOG_DEBUG("Shape registry does not contain shape id " MR_OBJ_FS_SHAPE_ID ", skipping", shape_id);
            continue;
        }

        reg.delete_shape(shape_id);
    }

    shape_ids.clear();
}

} // namespace mr::obj
