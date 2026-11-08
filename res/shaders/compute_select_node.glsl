#version 430 core

/* FIXME: placeholder */

/* shared defines */
#define MR_SSBO_INDEX_OUT_SELECTED_NODE_ID 1

layout (local_size_x = 16, local_size_y = 16, local_size_z = 1) in;

layout(std430, binding = MR_SSBO_INDEX_OUT_SELECTED_NODE_ID) writeonly restrict buffer ssbo_out_selected_node_id {
    uint node_id;
};

void main() {
    node_id = 12345;
}
