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
    for (auto &[_, ptype] : map_id_type) {
        delete ptype;
    }

    map_id_type.clear();
    map_key_type.clear();
}

ObjectTypeId ObjectTypeRegistry::allocate_object_type() {
    ObjectType *ptype = new ObjectType;
    ObjectTypeId type_id = next_type_id++;

    ptype->id = type_id;

    assert(!map_id_type.contains(type_id));
    map_id_type[type_id] = ptype;

    return type_id;
}

ObjectTypeId ObjectTypeRegistry::add_object_type(const ObjectTypeData &data) {
    /* TODO: maybe allow same key if data is the same or similar? or allow different versions? */
    if (map_key_type.contains(data.key))
        return OBJECT_TYPE_ID_NULL;

    ObjectTypeId type_id = allocate_object_type();
    ObjectType *ptype = map_id_type[type_id];

    ptype->data = data;
    map_key_type[data.key] = ptype;

    registry_gen++;

    return type_id;
}

void ObjectTypeRegistry::delete_object_type(ObjectTypeId type_id) {
    assert(map_id_type.contains(type_id));

    ObjectType *ptype = map_id_type[type_id];
    map_key_type.erase(ptype->data.key);

    delete map_id_type[type_id];
    map_id_type.erase(type_id);
}

ObjectType &ObjectTypeRegistry::get_object_type(ObjectTypeId type_id) {
    return *map_id_type[type_id];
}

bool ObjectTypeRegistry::is_object_type_id_valid(ObjectTypeId type_id) {
    return map_id_type.contains(type_id);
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
    return map_id_type;
}

ObjectType *ObjectTypeRegistry::try_get_object_type_by_key(const std::string &key) {
    if (!map_key_type.contains(key))
        return NULL;

    return map_key_type[key];
}

} // namespace mr::obj
