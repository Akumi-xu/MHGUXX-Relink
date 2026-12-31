vec4 relink_filter(ivec2 p) { return vec4(0, 0, -1, texelFetch(sceneDepth, 2*p, 0).r); }
