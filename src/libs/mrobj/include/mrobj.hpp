#pragma once

#include <cinttypes>
#include <cstdint>
#include <glm/glm.hpp>
#include <limits>
#include <mrcommon.hpp>
#include <mrmath.hpp>
#include <string>
#include <string_view>
#include <unordered_map>

/*
 * TODO: add modifiers: array, mirror, etc. probably linked to an object in some order, should be
 * sent to the shader
 * BEFORE the object they are applied to
 */

/* TODO: maybe add a struct that owns the objects (to allow multiple tabs, etc.) */
namespace mr::obj {

/* ObjectType and ObjectTypeRegistry */

using ObjectTypeId = uint32_t;
inline constexpr ObjectTypeId OBJECT_TYPE_ID_NULL = std::numeric_limits<ObjectTypeId>::max();

struct ObjectTypeData {
    std::string key;
    std::string visible_name;
    std::string code;
    std::string entry_point; /* TODO: maybe this should be generated from key? */

    /* TODO: parameter mapping */

    /* TODO: change this to be not in attributes but in params */
    glm::vec4 attr0_default;
};

struct ObjectType {
    ObjectTypeId id;
    ObjectTypeData data;
};

class ObjectTypeRegistry {
  public:
    using MapIdType = std::unordered_map<ObjectTypeId, ObjectType *>;
    using MapKeyType = std::unordered_map<std::string, ObjectType *>;

    void init();
    void deinit();

    ObjectTypeId add_object_type(const ObjectTypeData &data); /* returns OBJECT_TYPE_ID_NULL on fail */
    void delete_object_type(ObjectTypeId type_id);
    ObjectType &get_object_type(ObjectTypeId type_id);
    bool is_object_type_id_valid(ObjectTypeId type_id);
    uint64_t get_registry_gen();
    void set_default_type(ObjectTypeId type_id);
    ObjectTypeId get_default_type();
    const MapIdType &get_object_types();
    ObjectType *try_get_object_type_by_key(const std::string &key); /* NULL if not found */

  private:
    MapIdType map_id_type;
    MapKeyType map_key_type;
    ObjectTypeId next_type_id; /* type ids are registry-local */
    uint64_t registry_gen;
    ObjectTypeId default_type_id;

    ObjectTypeId allocate_object_type();
};

/* Node */

using NodeId = uint64_t;
inline constexpr NodeId NODE_ID_NULL = std::numeric_limits<NodeId>::max();
inline constexpr uint64_t NODE_ID_MASK_POOL_IDX = UINT64_C(0x00000000FFFFFFFF);
inline constexpr uint32_t POOL_IDX_NULL = std::numeric_limits<uint32_t>::max();

#define MR_OBJ_FS_NODE_ID "0x%" PRIx64

/* WARNING: SERIZLIZED! */
enum class NodeType {
    SCENE = 0,
    OBJECT = 1,
};

/* WARNING: SERIZLIZED! */
enum class NodeOperation {
    NONE = 0,
    UNION = 1,
    INTERSECT = 2,
    SUBTRACT = 3,
};

struct NodeRef;

struct NodeDataScene {
    NodeId first_child_id;
    NodeId last_child_id;
};

struct NodeDataObject {
    ObjectTypeId obj_type_id;
    glm::vec4 attr0; /* currently this is only one attribute */
};

/* TODO: maybe use std::variant */
struct NodeData {
    NodeDataScene scene;
    NodeDataObject object;
};

struct Node {
    NodeId id = NODE_ID_NULL;
    /* TODO: maybe change from string to some statically sized storage type (and add max name length) */
    NodeType type;
    std::string name;
    NodeOperation op;
    float op_factor; /* operation smoothing factor */

    math::UniformTransform _transform; /* do not access directly */
    glm::mat4 _model_global;           /* do not access directly */
    bool _model_global_dirty = true;   /* do not access directly; only valid for non-orphan nodes */

    NodeData data;

    NodeId prev_child_id;
    NodeId next_child_id;
    NodeId parent_id;

    /* make node non-copyable to prevent accidentaly copying the result of get_node */
    Node(const Node &) = delete;
    Node &operator=(const Node &) = delete;
    Node(Node &&) = default;
    Node &operator=(Node &&) = default;
    Node() = default;

    const math::UniformTransform &get_transform() const;
    void set_transform(const math::UniformTransform &ut);

    const glm::mat4 &get_model_global();
};

void init();
void deinit();

Node &get_node(NodeId node_id);
NodeId get_root_node_id();
ObjectTypeRegistry &get_object_type_registry();

bool node_exists(NodeId node_id);

NodeId create_node(NodeType node_type, std::string_view node_name);
void delete_node(NodeId node_id);

void add_child(NodeId parent_id, NodeId child_id, NodeId prev_child_id);
void remove_child(NodeId child_id);

void clear_root_scene();

constexpr uint32_t get_gen(NodeId node_id) {
    return (uint32_t)(node_id >> 32);
}

bool is_valid_pool_idx(uint32_t idx);

/* use with caution */
constexpr uint32_t get_pool_idx(NodeId node_id) {
    return (uint32_t)(node_id & NODE_ID_MASK_POOL_IDX);
}

/* use with caution */
NodeId get_node_id_by_pool_idx(uint32_t pool_idx);

/* NodeRef */

struct SceneRef;

struct NodeRef {
    NodeId node_id;

    constexpr NodeRef();
    explicit constexpr NodeRef(NodeId node_id);

    constexpr Node *operator->();
    constexpr bool operator==(NodeRef other);
    constexpr bool operator!=(NodeRef other);

    static constexpr NodeRef null();
    constexpr bool is_null();

    constexpr NodeRef get_prev_child();
    constexpr NodeRef get_next_child();
    constexpr SceneRef get_parent();

    /* implies !is_null() */
    constexpr bool exists();

    constexpr void add_child(NodeRef child, NodeRef prev_child);
    constexpr void orphan();
};

struct SceneRef : NodeRef {
    constexpr SceneRef();
    explicit constexpr SceneRef(NodeRef node);
    explicit constexpr SceneRef(NodeId node_id);

    constexpr NodeRef get_first_child();
    constexpr NodeRef get_last_child();
};

/* NodeRef implementation */

constexpr NodeRef::NodeRef() : node_id(NODE_ID_NULL) {}
constexpr NodeRef::NodeRef(NodeId node_id) : node_id(node_id) {}

constexpr Node *NodeRef::operator->() {
    return &get_node(node_id);
}
constexpr bool NodeRef::operator==(NodeRef other) {
    return node_id == other.node_id;
}
constexpr bool NodeRef::operator!=(NodeRef other) {
    return node_id != other.node_id;
}

constexpr NodeRef NodeRef::null() {
    return NodeRef(NODE_ID_NULL);
}
constexpr bool NodeRef::is_null() {
    return node_id == NODE_ID_NULL;
}

constexpr NodeRef NodeRef::get_prev_child() {
    return NodeRef((*this)->prev_child_id);
}
constexpr NodeRef NodeRef::get_next_child() {
    return NodeRef((*this)->next_child_id);
}
constexpr SceneRef NodeRef::NodeRef::get_parent() {
    return SceneRef((*this)->parent_id);
}
constexpr bool NodeRef::exists() {
    return obj::node_exists(node_id);
}
constexpr void NodeRef::add_child(NodeRef child, NodeRef prev_child) {
    obj::add_child(node_id, child.node_id, prev_child.node_id);
}
constexpr void NodeRef::orphan() {
    obj::remove_child(node_id);
}

/* SceneRef implementation */

constexpr SceneRef::SceneRef() : NodeRef() {}
constexpr SceneRef::SceneRef(NodeRef node) : NodeRef(node.node_id) {}
constexpr SceneRef::SceneRef(NodeId node_id) : NodeRef(node_id) {}

constexpr NodeRef SceneRef::get_first_child() {
    return NodeRef((*this)->data.scene.first_child_id);
}
constexpr NodeRef SceneRef::get_last_child() {
    return NodeRef((*this)->data.scene.last_child_id);
}

} // namespace mr::obj
