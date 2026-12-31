vec4 relink_filter(ivec2 p) { return vec4(texelFetch(inputImage, p, 0).rgb * scene.p.z, 1.0); }
