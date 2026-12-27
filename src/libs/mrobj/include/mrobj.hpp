#pragma once

#include <cstdint>
#include <glm/glm.hpp>
#include <limits>
#include <map>
#include <mrcommon.hpp>
#include <mrmath.hpp>
#include <string>
#include <unordered_map>
#include <vector>

/*
 * TODO: add modifiers: array, mirror, etc. probably linked to an object in some order, should be
 * sent to the shader
 * BEFORE the object they are applied to
 */

/* TODO: maybe add a struct that owns the objects (to allow multiple tabs, etc.) */
namespace mr::obj {

/* Shape, ShapeRegistry, ShapeSet */

using ShapeId = uint32_t;
inline constexpr ShapeId SHAPE_ID_NULL = std::numeric_limits<ShapeId>::max();

#define MR_OBJ_FS_SHAPE_ID MR_FS_U32

struct ShapeData {
    std::string key; /* also defines GLSL entry point name */
    std::string visible_name;
    std::string code;

    /* TODO: parameter mapping */

    /* TODO: change this to be not in attributes but in params */
    glm::vec4 attr0_default;
};

/* TODO: maybe rename this and all related to "Shape" */
struct Shape {
    ShapeId id;
    ShapeData data;
};

class ShapeRegistry {
  public:
    using MapIdShape = std::unordered_map<ShapeId, Shape *>;
    using MapKeyShape = std::map<std::string, Shape *>;

    void init();
    void deinit();

    ShapeId add_shape(const ShapeData &data, std::string &error); /* returns SHAPE_ID_NULL on fail */
    void delete_shape(ShapeId shape_id);
    Shape &get_shape(ShapeId shape_id);
    bool is_shape_id_valid(ShapeId shape_id);
    void set_default_shape(ShapeId shape_id);
    ShapeId get_default_shape();
    const MapIdShape &get_shapes();                      /* unordered */
    const MapKeyShape &get_map_key_shape();              /* ordered by key */
    Shape *try_get_shape_by_key(const std::string &key); /* NULL if not found */

  private:
    MapIdShape map_id_shape;
    MapKeyShape map_key_shape;
    ShapeId next_shape_id; /* shape ids are registry-local */
    ShapeId default_shape_id;

    ShapeId allocate_shape();
};

/* helper struct representing a set of shape ids */
struct ShapeSet {
    std::vector<ShapeId> shape_ids;

    ShapeId add(ShapeRegistry &reg, const ShapeData &shape_data, std::string &error);
    void remove_all(ShapeRegistry &reg);
};

/* Node */

using NodeId = uint64_t;
inline constexpr NodeId NODE_ID_NULL = std::numeric_limits<NodeId>::max();
inline constexpr uint64_t NODE_ID_MASK_POOL_IDX = UINT64_C(0x00000000FFFFFFFF);
inline constexpr uint32_t POOL_IDX_NULL = std::numeric_limits<uint32_t>::max();

#define MR_OBJ_FS_NODE_ID MR_FS_X64

using NodeRevision = uint64_t;
inline constexpr NodeRevision NODE_REVISION_INVALID = 0;

#define MR_OBJ_FS_NODE_REVISION MR_FS_U64

/* WARNING: SERIALIZED! */
enum class NodeType {
    SCENE = 0,
    OBJECT = 1,
};

/* WARNING: SERIALIZED! */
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
    ShapeId shape_id;
    glm::vec4 color;
    glm::vec4 attr0; /* currently this is only one attribute */
};

/* TODO: maybe use std::variant */
struct NodeData {
    NodeDataScene scene;
    NodeDataObject object;
};

/* TODO: maybe change name from string to some statically sized storage type (and add max name length) */
struct Node {
    NodeId id = NODE_ID_NULL;
    NodeRevision revision;
    NodeType type; /* must not be changed after the node has been created */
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

    Node() = default;

    const math::UniformTransform &get_transform() const;
    void set_transform(const math::UniformTransform &ut);

    const glm::mat4 &get_model_global();
};

struct NodeTreeStat {
    uint32_t object_node_cnt;
    uint32_t scene_node_cnt; /* includes root node */
};

void init();
void deinit();

Node &get_node(NodeId node_id);
NodeId get_root_node_id();
ShapeRegistry &get_shape_registry();

bool node_exists(NodeId node_id);

NodeId create_node(NodeType node_type, std::string node_name);
void delete_node(NodeId node_id);

void add_child(NodeId parent_id, NodeId child_id, NodeId prev_child_id);
void remove_child(NodeId child_id);

bool is_ancestor_incl(NodeId ancestor, NodeId descendant);
size_t get_node_depth(NodeId node_id);
size_t get_subtree_scene_depth(NodeId node_id);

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

NodeRevision bump_revision(NodeId node_id);

void store_compact(std::vector<Node> &v);
void apply_compact(const std::vector<Node> &v);

const NodeTreeStat &get_node_tree_stat();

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
    constexpr bool is_null(); /* prefer using exists() */

    constexpr NodeRef get_prev_child();
    constexpr NodeRef get_next_child();
    constexpr SceneRef get_parent();

    /* implies !is_null() */
    inline bool exists();

    inline void add_child(NodeRef child, NodeRef prev_child);
    inline void orphan();
    inline bool is_descendant_of_incl(NodeRef ancestor);
    inline size_t get_depth();
    inline size_t get_subtree_scene_depth();

    inline NodeRevision bump_revision();
};

struct SceneRef : NodeRef {
    constexpr SceneRef();
    explicit constexpr SceneRef(NodeRef node);
    explicit constexpr SceneRef(NodeId node_id);

    constexpr NodeRef get_first_child();
    constexpr NodeRef get_last_child();

    inline bool is_ancestor_of_incl(NodeRef descendant);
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
inline bool NodeRef::exists() {
    return obj::node_exists(node_id);
}
inline void NodeRef::add_child(NodeRef child, NodeRef prev_child) {
    obj::add_child(node_id, child.node_id, prev_child.node_id);
}
inline void NodeRef::orphan() {
    obj::remove_child(node_id);
}
inline bool NodeRef::is_descendant_of_incl(NodeRef ancestor) {
    return is_ancestor_incl(ancestor.node_id, node_id);
}
inline size_t NodeRef::get_depth() {
    return get_node_depth(node_id);
}
inline size_t NodeRef::get_subtree_scene_depth() {
    return obj::get_subtree_scene_depth(node_id);
}
inline NodeRevision NodeRef::bump_revision() {
    return obj::bump_revision(node_id);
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
inline bool SceneRef::is_ancestor_of_incl(NodeRef descendant) {
    return is_ancestor_incl(node_id, descendant.node_id);
}

} // namespace mr::obj
