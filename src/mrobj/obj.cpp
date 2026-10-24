#include <mrobj.hpp>
#include <vector>

using namespace glm;

namespace mr::obj {

constexpr NodeId NODE_POOL_INIT_CAPACITY = 128;

struct NodePoolElem {
    Node node;
    NodeId free_next = NODE_ID_NULL;
};

struct NodePool {
    std::vector<NodePoolElem> slots;
    NodeId free_head = NODE_ID_NULL;

    void init(size_t initial_size) {
        assert(initial_size > 0);

        slots = std::vector<NodePoolElem>(initial_size);

        free_head = 0;
        for (size_t i = 0; i < slots.size() - 1; i++) {
            slots[i].free_next = i + 1;
        }
        slots[slots.size() - 1].free_next = NODE_ID_NULL;
    }

    void deinit() {
        slots.clear();
        slots.shrink_to_fit();
        free_head = NODE_ID_NULL;
    }

    NodeId get_slot() {
        if (free_head == NODE_ID_NULL) {
            free_head = slots.size();
            slots.resize(slots.size() * 2);

            for (size_t i = free_head; i < slots.size() - 1; i++) {
                slots[i].free_next = i + 1;
            }
            slots[slots.size() - 1].free_next = NODE_ID_NULL;
        }

        NodeId id = free_head;
        free_head = slots[free_head].free_next;

        return id;
    }

    void free_slot(NodeId id) {
        slots[id].free_next = free_head;
        free_head = id;
    }
};

NodePool pool;
NodeId root_node_id;

void init() {
    pool.init(NODE_POOL_INIT_CAPACITY);
    root_node_id = create_node(NodeType::SCENE, "__root");
}

void deinit() {
    /* nodes are cleared with a destructor */
    pool.deinit();
}

Node &get_node(NodeId node_id) {
    return pool.slots[node_id].node;
}

/* root node is always of type scene */
NodeId get_root_node_id() {
    return root_node_id;
}

/* invalidates all references to existing nodes */
NodeId create_node(NodeType node_type, std::string_view node_key) {
    /* just in case node_key references a key of an existing node */
    std::string key_copy(node_key);

    NodeId node_id = pool.get_slot();
    Node &node = get_node(node_id);

    node.node_key = std::move(key_copy);
    node.type = node_type;
    node.op = NodeOperation::NONE;
    node.op_factor = 0;
    node.pos = vec3(0, 0, 0);
    node.parent_id = NODE_ID_NULL;
    node.prev_child_id = NODE_ID_NULL;
    node.next_child_id = NODE_ID_NULL;

    node.data.object.attr0 = vec4(0, 0, 0, 0);
    node.data.scene.first_child_id = NODE_ID_NULL;

    return node_id;
}

/* does NOT remove the node from the parent before deleting */
static void delete_subtree(NodeId node_id) {
    Node &node = get_node(node_id);

    if (node.type == NodeType::SCENE) {
        NodeId child_id = node.data.scene.first_child_id;

        while (child_id != NODE_ID_NULL) {
            NodeId next_child_id = get_node(child_id).next_child_id;
            delete_subtree(child_id);
            child_id = next_child_id;
        }
    }

    node = {};

    pool.free_slot(node_id);
}

void delete_node(NodeId node_id) {
    assert(node_id != root_node_id);

    if (get_node(node_id).parent_id != NODE_ID_NULL)
        remove_child(node_id);

    delete_subtree(node_id);
}

/* if prev_child_id == NODE_ID_NULL, adds child as first child */
void add_child(NodeId parent_id, NodeId child_id, NodeId prev_child_id) {
    assert(child_id != root_node_id);

    Node &child = get_node(child_id);
    assert(child.parent_id == NODE_ID_NULL);

    Node &parent = get_node(parent_id);
    assert(parent.type == NodeType::SCENE);

    child.parent_id = parent_id;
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

    if (child.next_child_id != NODE_ID_NULL) {
        Node &next_child = get_node(child.next_child_id);

        next_child.prev_child_id = child_id;
    }
}

/* removes the child node from the parent, does not delete the child node */
void remove_child(NodeId child_id) {
    Node &child = get_node(child_id);
    assert(child.parent_id != NODE_ID_NULL);

    Node &parent = get_node(child.parent_id);
    assert(parent.type == NodeType::SCENE);

    if (child.prev_child_id == NODE_ID_NULL) {
        parent.data.scene.first_child_id = child.next_child_id;
    } else {
        Node &prev_child = get_node(child.prev_child_id);
        prev_child.next_child_id = child.next_child_id;
    }

    if (child.next_child_id != NODE_ID_NULL) {
        Node &next_child = get_node(child.next_child_id);

        next_child.prev_child_id = child.prev_child_id;
    }

    child.parent_id = NODE_ID_NULL;
    child.prev_child_id = NODE_ID_NULL;
    child.next_child_id = NODE_ID_NULL;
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
