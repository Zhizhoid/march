#include <mrobj.hpp>

#include "obj.hpp"

namespace mr::obj {

const math::UniformTransform &Node::get_transform() const {
    return _transform;
};

void make_model_global_dirty(NodeId node_id) {
    Node &node = get_node(node_id);

    /* if a node is dirty, it's children are already dirty */
    if (node._model_global_dirty)
        return;

    node._model_global_dirty = true;

    if (node.type == NodeType::OBJECT)
        return;

    NodeId child_id = node.data.scene.first_child_id;

    while (child_id != NODE_ID_NULL) {
        make_model_global_dirty(child_id);
        child_id = get_node(child_id).next_child_id;
    }
}

void Node::set_transform(const math::UniformTransform &ut) {
    _transform = ut;
    make_model_global_dirty(id);
}

const glm::mat4 &Node::get_model_global() {
    if (!_model_global_dirty) {
        return _model_global;
    }

    if (parent_id == NODE_ID_NULL) {
        _model_global = _transform.to_mat4();
    } else {
        const glm::mat4 &m_parent = get_node(parent_id).get_model_global();
        _model_global = m_parent * _transform.to_mat4();
    }

    _model_global_dirty = false;

    return _model_global;
}

} // namespace mr::obj
