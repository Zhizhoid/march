#include <mrobj.hpp>

#include "obj.hpp"

#include <algorithm>
#include <cstdint>
#include <mrlogs.hpp>
#include <mrmath.hpp>
#include <vector>

using namespace glm;

namespace mr::obj {

constexpr NodeId NODE_POOL_INIT_CAPACITY = 128;

struct NodePoolSlot {
    Node node;
    uint32_t free_prev_idx = POOL_IDX_NULL;
    uint32_t free_next_idx = POOL_IDX_NULL;
    bool occupied = false;
};

struct NodePool {
    std::vector<NodePoolSlot> slots;
    uint32_t free_head_idx = POOL_IDX_NULL;

    void init(size_t initial_size) {
        assert(initial_size > 0);
        slots = std::vector<NodePoolSlot>(initial_size);
        fill_empty_free_list(0, slots.size() - 1);
    }

    void deinit_no_free() {
        slots.clear();
        free_head_idx = POOL_IDX_NULL;
    }

    void deinit() {
        deinit_no_free();
        slots.shrink_to_fit();
    }

    uint32_t get_slot() {
        if (free_head_idx == POOL_IDX_NULL) {
            size_t prev_size = slots.size();
            slots.resize(slots.size() * 2);
            fill_empty_free_list(prev_size, slots.size() - 1);
        }

        uint32_t idx = free_head_idx;
        free_head_idx = slots[free_head_idx].free_next_idx;

        if (free_head_idx != POOL_IDX_NULL)
            slots[free_head_idx].free_prev_idx = POOL_IDX_NULL;

        slots[idx].occupied = true;

        return idx;
    }

    void free_slot(uint32_t idx) {
        slots[idx].occupied = false;
        slots[idx].free_next_idx = free_head_idx;
        free_head_idx = idx;
        slots[free_head_idx].free_prev_idx = POOL_IDX_NULL;
    }

    void force_occupy_slot(uint32_t idx) {
        assert(!slots[idx].occupied);

        uint32_t next_idx = slots[idx].free_next_idx;
        uint32_t prev_idx = slots[idx].free_prev_idx;

        if (next_idx != POOL_IDX_NULL)
            slots[next_idx].free_prev_idx = prev_idx;

        if (prev_idx != POOL_IDX_NULL)
            slots[prev_idx].free_next_idx = next_idx;

        if (idx == free_head_idx)
            free_head_idx = next_idx;

        slots[idx].occupied = true;
    }

  private:
    void fill_empty_free_list(uint32_t l, uint32_t r) {
        free_head_idx = l;
        for (uint32_t i = free_head_idx; i <= r; i++) {
            /* overflows are ok */
            slots[i].free_prev_idx = i - 1;
            slots[i].free_next_idx = i + 1;
        }
        slots[l].free_prev_idx = POOL_IDX_NULL;
        slots[r].free_next_idx = POOL_IDX_NULL;
    }
};

static NodePool pool;
static NodeId root_node_id;
static uint32_t next_node_gen = 0;
static NodeRevision next_node_revision = NODE_REVISION_INVALID + 1;
static ShapeRegistry shape_registry;
static NodeTreeStat stat;

static void stat_reset() {
    stat = {
        .object_node_cnt = 0,
        .scene_node_cnt = 0,
    };
}

static void stat_add_node(NodeType node_type) {
    switch (node_type) {
    case NodeType::SCENE:
        stat.scene_node_cnt++;
        break;
    case NodeType::OBJECT:
        stat.object_node_cnt++;
        break;
    }
}

static void stat_del_node(NodeType node_type) {
    switch (node_type) {
    case NodeType::SCENE:
        stat.scene_node_cnt--;
        break;
    case NodeType::OBJECT:
        stat.object_node_cnt--;
        break;
    }
}

void init() {
    pool.init(NODE_POOL_INIT_CAPACITY);
    stat_reset();
    root_node_id = create_node(NodeType::SCENE, "__root");
    shape_registry.init();
}

void deinit() {
    /* nodes are cleared with a destructor */
    pool.deinit();
    shape_registry.deinit();
}

ShapeRegistry &get_shape_registry() {
    return shape_registry;
}

/* reference may be invalidated, prefer to use NodeRef */
Node &get_node(NodeId node_id) {
    return pool.slots[get_pool_idx(node_id)].node;
}

/* root node is always of type scene */
NodeId get_root_node_id() {
    return root_node_id;
}

bool is_valid_pool_idx(uint32_t idx) {
    return idx < pool.slots.size() && pool.slots[idx].occupied;
}

bool node_exists(NodeId node_id) {
    if (node_id == NODE_ID_NULL)
        return false;

    uint32_t idx = get_pool_idx(node_id);

    if (!is_valid_pool_idx(idx))
        return false;

    return pool.slots[idx].node.id == node_id;
}

NodeId get_node_id_by_pool_idx(uint32_t idx) {
    if (!is_valid_pool_idx(idx))
        return NODE_ID_NULL;

    return pool.slots[idx].node.id;
}

static NodeRevision get_next_node_revision() {
    return next_node_revision++;
}

NodeRevision bump_revision(NodeId node_id) {
    return get_node(node_id).revision = get_next_node_revision();
}

static NodeId allocate_node_id() {
    uint64_t pool_idx = pool.get_slot();
    uint64_t gen = next_node_gen++;
    return (gen << 32) | pool_idx;
}

/* invalidates all references to existing nodes */
NodeId create_node(NodeType node_type, std::string node_name) {
    /* node_name is std::string just in case name references the name of an existing node */
    NodeId node_id = allocate_node_id();
    Node &node = get_node(node_id);

    node.id = node_id;
    node.revision = get_next_node_revision();
    node.type = node_type;
    node.name = std::move(node_name);
    node.op = NodeOperation::NONE;
    node.op_factor = 0;
    node._transform = math::UniformTransform();
    node._model_global = glm::identity<glm::mat4>();
    node._model_global_dirty = true;
    node.parent_id = NODE_ID_NULL;
    node.prev_child_id = NODE_ID_NULL;
    node.next_child_id = NODE_ID_NULL;

    node.data.object.color = vec4(1, 1, 1, 1);
    node.data.object.attr0 = vec4(0, 0, 0, 0);
    node.data.object.shape_id = SHAPE_ID_NULL;
    node.data.scene.first_child_id = NODE_ID_NULL;
    node.data.scene.last_child_id = NODE_ID_NULL;

    stat_add_node(node_type);

    return node_id;
}

void delete_node(NodeId node_id) {
    assert(node_id != root_node_id);

    Node &node = get_node(node_id);

    stat_del_node(node.type);

    if (node.parent_id != NODE_ID_NULL)
        remove_child(node_id);

    if (node.type == NodeType::SCENE) {
        while (node.data.scene.first_child_id != NODE_ID_NULL) {
            delete_node(node.data.scene.first_child_id);
        }
    }

    node = {};

    pool.free_slot(get_pool_idx(node_id));
}

/* if prev_child_id == NODE_ID_NULL, adds child as first child */
void add_child(NodeId parent_id, NodeId child_id, NodeId prev_child_id) {
    assert(child_id != root_node_id);
    assert(child_id != prev_child_id);

    Node &child = get_node(child_id);
    assert(child.parent_id == NODE_ID_NULL);

    Node &parent = get_node(parent_id);
    assert(parent.type == NodeType::SCENE);

    child.parent_id = parent_id; /* make_model_global_dirty is called later */
    child.prev_child_id = prev_child_id;

    if (prev_child_id == NODE_ID_NULL) {
        child.next_child_id = parent.data.scene.first_child_id;
        parent.data.scene.first_child_id = child_id;
    } else {
        Node &prev_child = get_node(prev_child_id);
        assert(prev_child.parent_id == parent_id);

        child.next_child_id = prev_child.next_child_id;
        prev_child.next_child_id = child_id;
    }

    if (prev_child_id == parent.data.scene.last_child_id) {
        parent.data.scene.last_child_id = child_id;
    }

    if (child.next_child_id != NODE_ID_NULL) {
        Node &next_child = get_node(child.next_child_id);

        next_child.prev_child_id = child_id;
    }

    make_model_global_dirty(child_id);
}

/* removes the child node from the parent, does not delete the child node */
void remove_child(NodeId child_id) {
    Node &child = get_node(child_id);
    assert(child.parent_id != NODE_ID_NULL);

    Node &parent = get_node(child.parent_id);
    assert(parent.type == NodeType::SCENE);

    if (child.prev_child_id != NODE_ID_NULL) {
        Node &prev_child = get_node(child.prev_child_id);
        prev_child.next_child_id = child.next_child_id;
    } else {
        parent.data.scene.first_child_id = child.next_child_id;
    }

    if (child.next_child_id != NODE_ID_NULL) {
        Node &next_child = get_node(child.next_child_id);
        next_child.prev_child_id = child.prev_child_id;
    } else {
        parent.data.scene.last_child_id = child.prev_child_id;
    }

    child.parent_id = NODE_ID_NULL;
    child.prev_child_id = NODE_ID_NULL;
    child.next_child_id = NODE_ID_NULL;

    make_model_global_dirty(child_id);
}

/* returns false if either ancestor or descendant does not exist */
/* also returns true if ancestor and descendant are the same node */
bool is_ancestor_incl(NodeId ancestor, NodeId descendant) {
    if (!node_exists(ancestor) || !node_exists(descendant))
        return false;

    if (get_node(ancestor).type != NodeType::SCENE)
        return false;

    NodeId node_id = descendant;

    while (node_id != root_node_id) {
        if (node_id == ancestor)
            return true;

        node_id = get_node(node_id).parent_id;
    }

    return false;
}

/* orphan node (e.g. root node) is at depth 0, its children are at depth 1, etc. */
size_t get_node_depth(NodeId node_id) {
    size_t cnt = 0;

    while (node_exists(node_id)) {
        node_id = get_node(node_id).parent_id;
        cnt++;
    }

    return cnt - 1;
}

/* If node_id points to an object, returns 0. */
/* Otherwise, returns the amount of scene nodes on the simple path from node_id to the lower-most scene node out of
 * node_id and all node_id's ancestor scene nodes. */
/* Traverses the whole sub-tree. */
size_t get_subtree_scene_depth(NodeId node_id) {
    if (!node_exists(node_id))
        return 0;

    Node &node = get_node(node_id);

    if (node.type != NodeType::SCENE)
        return 0;

    size_t max_child_subtree_depth = 0;

    for (NodeId child_id = node.data.scene.first_child_id; child_id != NODE_ID_NULL;
         child_id = get_node(child_id).next_child_id) {
        max_child_subtree_depth = std::max(max_child_subtree_depth, get_subtree_scene_depth(child_id));
    }

    /* +1 for self */
    return max_child_subtree_depth + 1;
}

void clear_root_scene() {
    NodeId child_id = get_node(root_node_id).data.scene.first_child_id;

    while (child_id != NODE_ID_NULL) {
        NodeId next_child_id = get_node(child_id).next_child_id;
        delete_node(child_id);
        child_id = next_child_id;
    }
}

void store_compact(std::vector<Node> &v) {
    for (const NodePoolSlot &slot : pool.slots) {
        if (slot.occupied)
            v.push_back(slot.node);
    }
}

void apply_compact(const std::vector<Node> &v) {
    uint32_t required_pool_size = pool.slots.size();

    for (const Node &node : v) {
        required_pool_size = std::max(required_pool_size, get_pool_idx(node.id) + 1);
    }

    pool.deinit_no_free();
    pool.init(required_pool_size);

    stat_reset();

    for (const Node &node : v) {
        uint32_t pool_idx = get_pool_idx(node.id);
        pool.force_occupy_slot(pool_idx);
        pool.slots[pool_idx].node = node;
        stat_add_node(node.type);
    }
}

const NodeTreeStat &get_node_tree_stat() {
    return stat;
}

} // namespace mr::obj
