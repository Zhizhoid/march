#include <mrobj.hpp>

#include "obj.hpp"

#include <cstdint>
#include <mrmath.hpp>
#include <vector>

using namespace glm;

namespace mr::obj {

constexpr NodeId NODE_POOL_INIT_CAPACITY = 128;

struct NodePoolSlot {
    Node node;
    uint32_t free_next_idx = POOL_IDX_NULL;
    bool occupied = false;
};

struct NodePool {
    std::vector<NodePoolSlot> slots;
    uint32_t free_head_idx = POOL_IDX_NULL;

    void init(size_t initial_size) {
        assert(initial_size > 0);

        slots = std::vector<NodePoolSlot>(initial_size);

        free_head_idx = 0;
        for (size_t i = 0; i < slots.size() - 1; i++) {
            slots[i].free_next_idx = i + 1;
        }
        slots[slots.size() - 1].free_next_idx = POOL_IDX_NULL;
    }

    void deinit() {
        slots.clear();
        slots.shrink_to_fit();
        free_head_idx = POOL_IDX_NULL;
    }

    uint32_t get_slot() {
        if (free_head_idx == POOL_IDX_NULL) {
            free_head_idx = (uint32_t)slots.size();
            slots.resize(slots.size() * 2);

            for (size_t i = (size_t)free_head_idx; i < slots.size() - 1; i++) {
                slots[i].free_next_idx = (uint32_t)i + 1;
            }
            slots[slots.size() - 1].free_next_idx = POOL_IDX_NULL;
        }

        uint32_t idx = free_head_idx;
        free_head_idx = slots[free_head_idx].free_next_idx;

        slots[idx].occupied = true;

        return idx;
    }

    void free_slot(uint32_t idx) {
        slots[idx].occupied = false;
        slots[idx].free_next_idx = free_head_idx;
        free_head_idx = idx;
    }
};

static NodePool pool;
static NodeId root_node_id;
static uint32_t next_node_gen = 0;
static ShapeRegistry shape_registry;

void init() {
    pool.init(NODE_POOL_INIT_CAPACITY);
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

static NodeId allocate_node_id() {
    uint64_t pool_idx = pool.get_slot();
    uint64_t gen = next_node_gen++;
    return (gen << 32) | pool_idx;
}

/* invalidates all references to existing nodes */
NodeId create_node(NodeType node_type, std::string_view node_name) {
    /* just in case name references the name of an existing node */
    std::string name_copy(node_name);

    NodeId node_id = allocate_node_id();
    Node &node = get_node(node_id);

    node.id = node_id;
    node.type = node_type;
    node.name = std::move(name_copy);
    node.op = NodeOperation::NONE;
    node.op_factor = 0;
    node._transform = math::UniformTransform();
    node._model_global = glm::identity<glm::mat4>();
    node._model_global_dirty = true;
    node.parent_id = NODE_ID_NULL;
    node.prev_child_id = NODE_ID_NULL;
    node.next_child_id = NODE_ID_NULL;

    node.data.object.attr0 = vec4(0, 0, 0, 0);
    node.data.object.shape_id = SHAPE_ID_NULL;
    node.data.scene.first_child_id = NODE_ID_NULL;
    node.data.scene.last_child_id = NODE_ID_NULL;

    return node_id;
}

void delete_node(NodeId node_id) {
    assert(node_id != root_node_id);

    Node &node = get_node(node_id);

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

void clear_root_scene() {
    NodeId child_id = get_node(root_node_id).data.scene.first_child_id;

    while (child_id != NODE_ID_NULL) {
        NodeId next_child_id = get_node(child_id).next_child_id;
        delete_node(child_id);
        child_id = next_child_id;
    }
}

} // namespace mr::obj
