#include <mrobj.hpp>

#include <cassert>

using namespace glm;

namespace mr::obj {

void ObjectTypeRegistry::init() {
    registry_gen = 0;
    next_type_id = 0;
    default_type_id = OBJECT_TYPE_ID_NULL;
}

void ObjectTypeRegistry::deinit() {
    for (auto &[_, ptype] : object_types) {
        delete ptype;
    }

    object_types.clear();
}

ObjectTypeId ObjectTypeRegistry::allocate_object_type() {
    ObjectType *ptype = new ObjectType;
    ObjectTypeId type_id = next_type_id++;

    ptype->id = type_id;

    assert(!object_types.contains(type_id));
    object_types[type_id] = ptype;

    return type_id;
}

bool ObjectTypeRegistry::check_for_collision(const ObjectTypeData &data) {
    /* FIXME: placeholder */
    (void)data;
    return true;
}

ObjectTypeId ObjectTypeRegistry::add_object_type(const ObjectTypeData &data) {
    if (!check_for_collision(data))
        return OBJECT_TYPE_ID_NULL;

    ObjectTypeId type_id = allocate_object_type();
    ObjectType *ptype = object_types[type_id];

    ptype->data = data;

    registry_gen++;

    return type_id;
}

void ObjectTypeRegistry::delete_object_type(ObjectTypeId type_id) {
    assert(object_types.contains(type_id));
    delete object_types[type_id];
    object_types.erase(type_id);
}

ObjectType &ObjectTypeRegistry::get_object_type(ObjectTypeId type_id) {
    return *object_types[type_id];
}

bool ObjectTypeRegistry::is_object_type_id_valid(ObjectTypeId type_id) {
    return object_types.contains(type_id);
}

uint64_t ObjectTypeRegistry::get_registry_gen() {
    return registry_gen;
}

void ObjectTypeRegistry::set_default_type(ObjectTypeId type_id) {
    default_type_id = type_id;
}
ObjectTypeId ObjectTypeRegistry::get_default_type() {
    return default_type_id;
}

const ObjectTypeRegistry::MapIdType &ObjectTypeRegistry::get_object_types() {
    return object_types;
}

} // namespace mr::obj
