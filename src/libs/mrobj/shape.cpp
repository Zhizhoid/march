#include <mrobj.hpp>

#include <cassert>

using namespace glm;

namespace mr::obj {

void ShapeRegistry::init() {
    registry_gen = 0;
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

ShapeId ShapeRegistry::add_shape(const ShapeData &data) {
    /* TODO: maybe allow same key if data is the same or similar? or allow different versions? */
    if (map_key_shape.contains(data.key))
        return SHAPE_ID_NULL;

    ShapeId shape_id = allocate_shape();
    Shape *pshape = map_id_shape[shape_id];

    pshape->data = data;
    map_key_shape[data.key] = pshape;

    registry_gen++;

    return shape_id;
}

void ShapeRegistry::delete_shape(ShapeId shape_id) {
    assert(map_id_shape.contains(shape_id));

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

uint64_t ShapeRegistry::get_registry_gen() {
    return registry_gen;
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

Shape *ShapeRegistry::try_get_shape_by_key(const std::string &key) {
    if (!map_key_shape.contains(key))
        return NULL;

    return map_key_shape[key];
}

} // namespace mr::obj
