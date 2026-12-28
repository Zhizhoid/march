/*
 * Source:
 * https://iquilezles.org/articles/distfunctions/
 * https://www.shadertoy.com/view/3ljcRh
 */
float example_box_frame_impl(vec3 p, vec3 b, float e) {
    p = abs(p)-b;
    vec3 q = abs(p+e)-e;
    return min(min(
      length(max(vec3(p.x,q.y,q.z),0.0))+min(max(p.x,max(q.y,q.z)),0.0),
      length(max(vec3(q.x,p.y,q.z),0.0))+min(max(q.x,max(p.y,q.z)),0.0)),
      length(max(vec3(q.x,q.y,p.z),0.0))+min(max(q.x,max(q.y,p.z)),0.0));
}

/* entry point function name must be the same as "key" in shape.json */
/* the signature of the entry point function must always be as shown here */
float example_box_frame(vec3 p, vec4 attr0) {
    return example_box_frame_impl(p, attr0.xyz, attr0.w);
}
