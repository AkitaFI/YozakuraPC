#version 330
in vec3 vertexPosition;
in vec2 vertexTexCoord;
uniform vec4 camera; // translation X, walk, yaw, pitch in calibrated view units
uniform vec4 lens;   // relative scale, aspect correction, bob, seconds
uniform int layer;  // 0..2 landscape, 3..4 actors
out vec2 uv;
out float proximity;
void main() {
    uv = vertexTexCoord;
    vec3 p = vertexPosition;
    float t = lens.w;
    bool actor = layer > 2;
    // Coordinates were unprojected along the reference camera's rays.
    // The mesh has positive forward depth, so w = z after translation.
    if (actor && t > 0.) {
        float phase = t * (layer == 3 ? 1.81 : 1.54) + float(layer);
        float head = 1.-smoothstep(.3,.87,uv.y);
        p.x += p.z * (.0028*sin(phase*.72)*head +
              .002*sin(phase*1.61+uv.y*13.)*smoothstep(.055,.16,abs(uv.x-(layer==3?.365:.618))));
        p.y += p.z * .0035*(sin(phase)-.28)*head;
    }
    proximity = 1.0/p.z;
    p.x -= camera.x;
    p.z -= camera.y;
    p.y -= lens.z;
    float c = cos(camera.z), s = sin(camera.z);
    p.xz = mat2(c,s,-s,c)*p.xz;
    c = cos(camera.w); s = sin(camera.w);
    p.yz = mat2(c,s,-s,c)*p.yz;
    gl_Position = vec4(p.x*lens.x*lens.y, p.y*lens.x,
                       1.002*p.z-.14, p.z);
}
