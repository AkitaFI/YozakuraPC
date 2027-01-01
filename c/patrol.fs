#version 330
in vec2 uv;
in float proximity;
out vec4 finalColor;
uniform sampler2D texture0, texture1, texture2;
uniform int layer;
uniform vec4 lens;
uniform vec4 quality; // texture, shadows, water, shader
uniform vec4 detail;  // scenery, foliage, particles, trace
uniform vec4 expression; // opacity, blink, speech, accent
void main() {
    float t = lens.w;
    if (layer > 2) {
        vec4 ink = texture(texture0, uv);
        if (ink.a < .004) discard;
        if (expression.y > 0.) {
            vec4 eyes = texture(texture1, uv);
            ink.rgb = mix(ink.rgb, eyes.rgb, eyes.a*expression.y);
        }
        if (expression.z > 0.) {
            vec4 lips = texture(texture2, uv);
            ink.rgb = mix(ink.rgb, lips.rgb, lips.a*expression.z);
        }
        float rim = 0.;
        if (quality.w >= 2.)
            rim = max(0.,ink.a-texture(texture0,uv+vec2(-.0018,-.0028)).a);
        ink.rgb += vec3(.36,.29,.53)*rim + expression.w*vec3(.065,.04,.033);
        finalColor = ink;
        return;
    }
    // Texture1 stores separate water, foliage and lamp masks; texture2
    // stores inverse depth used for occlusion towards the sun or moon.
    vec3 m = texture(texture1,uv).rgb;
    vec2 p = uv;
    float water = m.r;
    float wave = 0.;
    if (quality.z >= 0. && water>.01) {
        float v = 1.+uv.y;
        wave = sin(uv.y*396.*v+2.3*t+sin(uv.x*34.+1.4*t)*1.3);
        if (quality.z > .5)
            wave += .6*sin(uv.y*781.-3.9*t+uv.x*57.+sin(uv.x*93.-t));
        if (quality.z > 1.5)
            wave += .32*sin(uv.y*1411.+uv.x*132.+5.*t);
        p += water*wave*vec2(.0008,.00045)*(.7+.47*quality.z);
    }
    if (detail.y > 0. && m.g > .01) {
        float gust = sin(uv.x*25.+uv.y*8.-t*1.63)+.49*sin(37.*uv.y+3.1*t);
        p += m.g*gust*vec2(.00051,-.00028)*detail.y;
    }
    float soft = .39*(3.-quality.x) + max(.0,.27-proximity)*.94*(3.-detail.x);
    vec3 c = texture(texture0,p,soft).rgb;
    bool warm = layer==0;
    vec2 light = warm ? vec2(.414,.339) : (layer==1 ? vec2(.387,.125) : vec2(.391,.076));
    vec3 tint = warm ? vec3(1.,.595,.3) : vec3(.63,.61,1.);
    vec2 d = (uv-light)*vec2(1.77778,1.);
    float lamp = m.b*(.8+.12*sin(t*3.52+uv.x*72.)+.08*sin(7.5*t+uv.y*90.));
    float lit = exp(-dot(d,d)*(warm?9.:17.));
    // A single local depth comparison keeps contact shading available on
    // lighter profiles, independently of the optional longer ray march.
    if (quality.y >= 0. && detail.w < .5) {
        float h = texture(texture2,uv).r;
        float blocker = textureLod(texture2,mix(uv,light,.018),1.).r;
        c *= 1. - (.036+.019*quality.y)*smoothstep(.015,.14,blocker-h);
    }
    if (quality.y >= 0. && detail.w>.5) {
        float occ = 0.;
        float height = texture(texture2,uv).r;
        int count = 3+int(quality.y)*3;
        for (int i=1;i<=12;i++) {
            if (i>count) break;
            float u = float(i)*.58/float(count);
            float h = textureLod(texture2,mix(uv,light,u),1.).r;
            occ = max(occ,smoothstep(.025,.24,h-height+.07*u));
        }
        c *= 1.-.115*occ;
        lit *= 1.-occ;
    }
    if (quality.w > 0.) {
        float ray = sin(atan(d.x,abs(d.y)+.00002)*51.+.15*t);
        c += tint * lit * (.023+quality.w*.008+ray*.009) * (1.-m.g);
        if (quality.w>1.) {
            float haze = sin(uv.y*52.+.39*t+sin(uv.x*9.-t*.19));
            c += tint*exp(-75.*pow(abs(uv.y-.51),2.))*(.013+.009*haze);
        }
    }
    if (quality.z<0.) c = mix(c,vec3(.1,.09,.18),.51*water);
    else {
        float gleam = exp(-55.*abs(p.x-(warm?.436:.39)));
        c += tint*water*gleam*max(0.,wave)*(.045+quality.z*.06);
    }
    c += vec3(1.,.51,.22)*lamp*(.03+.057*detail.z);
    finalColor = vec4(c,expression.x);
}
