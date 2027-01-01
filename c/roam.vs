#version 330 core
layout(location=0) in vec3 vertexPosition;
layout(location=1) in vec2 vertexTexCoord;
layout(location=2) in vec3 vertexNormal;
layout(location=3) in vec4 vertexColor;
uniform mat4 mvp;
uniform vec4 eyeTime, detail;
out vec3 position, normal, tint;
out vec2 seam;
flat out int material, companion;
void main(){
    position = vertexPosition;
    normal = vertexNormal;
    seam = vertexTexCoord;
    tint = vertexColor.rgb;
    material = int(vertexColor.a * 255.0 + 0.5);
    companion=material/32; material=material%32;
    if((material==10 || material==21) && position.y>2.7){
        // Long gusts bend each crown together; the lighter tips flutter.
        float phase=dot(position.xz,vec2(.35,.23));
        float tip=min(position.y-2.7,3.4);
        float gust=sin(eyeTime.w*1.16+phase)+.35*sin(eyeTime.w*2.04-position.z*.8);
        float flutter=sin(eyeTime.w*3.26+position.x*2.1+position.z*1.92);
        position.xz+=(.009+detail.y*.006)*tip*vec2(gust+.22*flutter,.63*cos(phase-eyeTime.w)+.25*flutter);
    }
    gl_Position = mvp * vec4(position,1.0);
}
