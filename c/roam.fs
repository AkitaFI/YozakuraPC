#version 330 core
in vec3 position, normal, tint;
in vec2 seam;
flat in int material, companion;
uniform sampler2D albedo, surface, shadowMap, expressions, uniforms;
uniform sampler2D pondMap, bridgeArt, bridgeMask, cherryArt;
uniform vec4 scenery;
uniform vec4 pondInfo; // inverse viewport, water height, -1 mirror / 0 fallback / 1 sample
uniform vec4 eyeTime, quality, detail, shadowInfo;
uniform mat4 lightMatrix;
uniform vec4 contacts[10];
out vec4 finalColor;

float sat(float v){return clamp(v,0.,1.);}
float rand2(vec2 p){
    vec3 q=fract(p.xyx*vec3(.1031,.103,.0973));
    q+=dot(q,q.yzx+33.33);
    return fract((q.x+q.y)*q.z);
}
float noise(vec2 p){
    vec2 i=floor(p), f=fract(p);
    f=f*f*(3.-2.*f);
    return mix(mix(rand2(i),rand2(i+vec2(1,0)),f.x),
               mix(rand2(i+vec2(0,1)),rand2(i+1.),f.x),f.y);
}
// A common world-space direction for the disc, scattered light and
// specular trail. Reflect the light in wet stone as well as open water.
const vec3 sunsetAxis=vec3(-.207,.231,-1.);
vec3 sky(vec3 d){
    float rise=sat(d.y);
    vec3 low=mix(vec3(.224,.143,.438),vec3(.462,.19,.438),detail.w);
    vec3 high=mix(vec3(.036,.031,.192),vec3(.072,.047,.285),detail.w);
    vec3 c=mix(low,high,sqrt(sat(rise*1.6)));
    // The low sun belongs to the world, so orbiting the camera takes it
    // behind the branches. The reflection pass evaluates the same sky.
    if(detail.w>.001){
        vec3 sunDir=normalize(sunsetAxis);
        float r=length(d-sunDir);
        vec2 p=d.xz/(.26+rise);
        p=p*vec2(1.42,6.5)+eyeTime.w*vec2(.008,.003);
        float cloud=.54*noise(p)+.29*noise(2.2*p)+.17*noise(4.9*p);
        vec3 dusk=mix(vec3(1.,.43,.24),vec3(.83,.22,.36),smoothstep(.02,.31,rise));
        dusk=mix(dusk,vec3(.245,.153,.425),smoothstep(.24,.60,rise+.13*(cloud-.5)));
        dusk=mix(dusk,vec3(.505,.114,.28)+.30*rise,.46*smoothstep(.39,.67,cloud));
        dusk+=vec3(.41,.38,.16)*exp(-3.6*r)+vec3(.49,.54,.36)*exp(-10.*r);
        dusk+=vec3(.09,.17,.09)*(1.-smoothstep(.06,.30,r))*smoothstep(.24,.61,cloud);
        dusk=mix(dusk,vec3(1.,.957,.773),1.-smoothstep(.034,.037,r));
        if(detail.w>=.999)return dusk;
        c=mix(c,dusk,detail.w);
    }
    vec2 uv=d.xz/(.23+rise);
    vec2 coord=uv*vec2(1.8,4.3)+eyeTime.w*.009;
    float cloud=noise(coord)*.54+.28*noise(coord*2.18)+.18*noise(coord*4.6);
    float bank=smoothstep(.44,.67,cloud);
    c+=vec3(.06,.077,.166)*bank+vec3(.086,.043,.102)*smoothstep(.62,.72,cloud)*detail.w;
    vec2 cell=uv*59.;
    float stars=step(.977,rand2(floor(cell)))*(1.-smoothstep(.015,.16,length(fract(cell)-.5)));
    c+=stars*(1.-.78*bank)*smoothstep(.07,.3,rise)*.72;
    bool portrait=shadowInfo.w>.5;
    vec3 moon=portrait?vec3(1.,.1415,-.069):vec3(-.188,.307,-1.);
    float r=length(d-normalize(moon))*(portrait?2.38:1.);
    if(portrait)c=mix(vec3(.098,.134,.395),vec3(.045,.065,.266),rise*2.2)
                +bank*vec3(.099,.066,.144)+.7*stars;
    c+=vec3(.19,.36,.75)*exp(-r*7.)+vec3(.4,.63,.79)*exp(-r*21.);
    float craters=noise(uv*39.)*.125+noise(uv*113.)*.039;
    return mix(c,vec3(1.006,1.08,1.17)-craters,1.-smoothstep(.053,.055,r));
}
// Perspective projection of a circular floor in the inspection stage.
vec3 studio(vec3 ray){
    vec2 uv=gl_FragCoord.xy*pondInfo.xy;
    vec2 q=(uv-.5)*vec2(pondInfo.y/pondInfo.x,1.);
    float haze=exp(-dot(q,q)*4.1);
    vec3 c=vec3(.056,.036,.19)+haze*vec3(.127,.098,.307);
    c+=vec3(.10,.055,.175)*exp(-7.*abs(q.y+.197));
    vec2 st=q*vec2(21.,21.)+vec2(.0,-eyeTime.w*.057);
    float star=rand2(floor(st));
    vec2 pt=fract(st)-vec2(.22+.56*fract(63.8*star),.18+.67*fract(9.65*star));
    c+=vec3(.54,.69,1.)*smoothstep(.946,1.,star)*exp(-length(pt)*33.);
    if(ray.y<-.001){
        vec3 pos=eyeTime.xyz+ray*((.035-eyeTime.y)/ray.y);
        float r=length(pos.xz);
        if(r<1.8){
            float d=min(abs(r-.736),abs(r-.772));
            float aa=clamp(fwidth(r),.002,.025);
            float ring=1.-smoothstep(.002,.003+aa,d);
            float glint=pow(max(0.,cos(atan(pos.x,pos.z)*12.)),18.)*exp(-abs(r-.706)*71.);
            c+=vec3(.15,.26,.58)*exp(-d*13.)+vec3(.34,.55,.81)*(ring+glint);
            c+=vec3(.085,.148,.275)*(1.-smoothstep(.64,.78,r));
            c*=1.-.84*exp(-dot(pos.xz*vec2(1.9,4.),pos.xz*vec2(1.9,4.)));
        }
    }
    return c;
}
float shadow3(vec3 n){
    if(shadowInfo.x<.5)return 1.;
    vec3 uv=(lightMatrix*vec4(position+n*.022,1.)).xyz*.5+.5;
    float edge=max(abs(uv.x-.5),abs(uv.y-.5));
    if(edge>.499||uv.z>1.||uv.z<0.)return 1.;
    int radius=quality.y>=2.?1:0;
    float weight=0.;
    for(int y=-radius;y<=radius;y++)for(int x=-radius;x<=radius;x++){
        vec2 p=uv.xy+vec2(x,y)/shadowInfo.x;
        weight+=step(uv.z-.00072,texture(shadowMap,p).r);
    }
    return mix(weight/(radius==1?9.:1.),1.,smoothstep(.424,.499,edge));
}
float lamp(vec2 q){
    float d=length(q-vec2(-8.,9.));
    q.x=abs(q.x);
    d=min(d,length(q-vec2(3.60,20.05)));
    d=min(d,length(q-vec2(2.55,28.)));
    q.y=abs(q.y);
    d=min(d,length(q-vec2(2.48,14.7)));
    d=min(d,length(q-vec2(clamp(round(q.x/6.),1.,3.)*6.,9.65)));
    d=min(d,length(q-vec2(16.,5.)));
    return 1./(1.+2.1*d*d);
}
float paperLight(vec3 delta,vec3 n){
    float d2=dot(delta,delta);
    float incidence=max(0.,dot(n,delta)*inversesqrt(.01+d2));
    return (.17+.83*incidence)/(1.+1.86*d2);
}
float lanterns(vec3 p,vec3 n){
    float side=sign(p.x);
    float nearest=clamp(round(p.z*.25),-2.,2.)*4.;
    float row=clamp(round((abs(p.x)-2.47)/1.86),0.,3.);
    float warm=lamp(p.xz)/(1.+1.4*(p.y-1.1)*(p.y-1.1));
    warm+=paperLight(vec3(side*2.08,1.315,nearest< -7.9?-7.555:nearest)-p,n)*1.65;
    warm+=paperLight(vec3(side*1.52,2.51,-8.)-p,n);
    warm+=paperLight(vec3(side*(2.47+1.86*row),2.89,-17.42)-p,n);
    warm+=paperLight(vec3(side*5.,2.8,-2.)-p,n)*.77;
    return warm;
}
vec3 pondColor(vec3 v,float visibility){
    vec2 p=position.xz;
    float t=eyeTime.w;
    // Waves in metres, attenuated when a pixel covers several short crests.
    float fine=1.-smoothstep(.038,.29,length(fwidth(p)));
    float swell=sin(dot(p,vec2(3.05,4.8))+.93*t+1.8*noise(.87*p-.16*t));
    float ripple=sin(dot(p,vec2(6.3,-15.4))-1.67*t+swell*1.27);
    float small=sin(dot(p,vec2(14.7,26.4))+2.4*t+ripple*.83)*fine;
    vec2 slope=vec2(swell*.51+ripple*.56, .33*swell-.7*ripple+.52*small);
    vec3 ray=reflect(-v,normalize(vec3(.037*slope.x,1.,.048*slope.y)));
    float edge=min(13.2-abs(p.x),8.17-abs(p.y));
    vec3 base=mix(vec3(.066,.162,.301),vec3(.039,.053,.179),smoothstep(0.,1.7,edge+.044*swell));
    base=mix(base,vec3(.284,.073,.163)+.031*swell,detail.w);
    base*=.57+.43*visibility;
    if(quality.z<0.)return base+.017*slope.y;
    vec3 reflected;
    if(pondInfo.w>0.){
        vec2 uv=gl_FragCoord.xy*pondInfo.xy;
        vec2 offset=slope*vec2(.0038,.0102)*smoothstep(.0,.18,edge);
        reflected=texture(pondMap,uv+offset).rgb;
        // Broaden the vertical trails of actual reflected paper lanterns.
        vec3 glow=reflected;
        if(quality.z>=2.){
            vec2 stepY=vec2(0.,.009+.004*swell);
            glow+=texture(pondMap,uv+offset-stepY).rgb+texture(pondMap,uv+offset+stepY).rgb;
            glow*=.33333;
        }
        float ember=smoothstep(.49,.96,glow.r)*smoothstep(.02,.29,glow.g-glow.b);
        reflected+=vec3(.69,.29,.075)*ember*(1.+.27*small);
    }else{
        reflected=sky(ray)*.68+vec3(.72,.28,.09)*lamp(p+.16*slope);
    }
    float fresnel=pow(1.-sat(v.y),3.);
    vec3 color=mix(base,reflected*vec3(.92,.93,1.),.47+.3*fresnel);
    float glint=pow(sat(dot(ray,normalize(vec3(-.188,.307,-1.)))),220.);
    vec3 sun=normalize(sunsetAxis);
    float fire=exp(-22.*abs(ray.x-sun.x)-3.*abs(ray.y-sun.y))*sat(-ray.z);
    vec3 trail=vec3(1.,.47,.18)*fire*(.81+.18*swell+.12*small);
    return color+visibility*(mix(vec3(.75,.77,1.)*glint,trail,detail.w)+.02*small);
}
vec3 landscape(vec3 base){
    if(scenery.x<=0.)return base;
    vec2 uv=gl_FragCoord.xy*pondInfo.xy;
    uv.y=1.-uv.y;
    uv=(uv-.5)*vec2(scenery.y*9./16.,1.)*(1.+.34*(1.-scenery.z))+.5;
    vec2 d=abs(uv-.5);
    float edge=max(d.x,d.y);
    float opacity=scenery.x;
    if(scenery.y>16./9. || scenery.z<1.)opacity*=1.-smoothstep(.465,.5,edge);
    vec3 mask=texture(bridgeMask,uv).rgb;
    float t=eyeTime.w;
    float wave=sin(uv.y*395.+2.1*t+sin(uv.x*32.+1.3*t));
    float sway=sin(uv.x*27.+uv.y*9.-1.44*t)+.44*sin(34.*uv.y+3.*t);
    uv+=vec2(.0008,.00035)*wave*mask.r*max(quality.z,0.);
    uv+=vec2(.00036,-.00028)*sway*mask.g*max(detail.y,0.);
    vec3 garden=texture(bridgeArt,uv).rgb;
    garden*=1.+.035*mask.b*sin(2.7*t+uv.x*36.);
    return mix(base,garden,opacity);
}
void main(){
    // Dither the companion when the orbit passes directly behind her.
    if(pondInfo.w>=0. && companion!=0 && shadowInfo.y>0. && rand2(floor(gl_FragCoord.xy))<shadowInfo.y)discard;
    vec3 delta=eyeTime.xyz-position;
    float dist=length(delta);
    vec3 v=normalize(delta);
    if(material==15){finalColor=vec4(landscape(shadowInfo.z>.5 && pondInfo.w>=0.?studio(-v):sky(-v)),1);return;}
    // Hide only the near-side rail and lanterns between the orbit lens
    // and the pair. Keep their shadows, reflections and the distant rail.
    if(scenery.w>.5 && position.y>.08 && abs(abs(position.x)-2.08)<.43){
        vec2 center=vec2(1.,-1.005);
        if(dot(position.xz-center,normalize(eyeTime.xz-center))>.44)discard;
    }
    vec3 n=normalize(normal);
    if(dot(n,v)<0.)n=-n;
    vec3 light=normalize(mix(vec3(-.48,.84,.38),vec3(-.19,.52,-.87),detail.w));
    if(material==21){
        vec4 flower=texture(cherryArt,seam,-.35);
        if(flower.a < .42)discard;
        float facing=.5+.5*abs(dot(n,light));
        float lit=pondInfo.w<0.?.58:shadow3(n);
        vec3 dusk=vec3(1.21,.78,.517);
        vec3 moon=vec3(.95,.79,.985);
        vec3 bough=flower.rgb*mix(moon,dusk,detail.w)*(.57+.49*lit*facing);
        bough+=vec3(.067,.022,.043)*facing;
        vec3 mist=mix(vec3(.113,.098,.334),vec3(.49,.16,.219),detail.w);
        bough=mix(bough,mist,.8*smoothstep(5.,48.,dist));
        finalColor=vec4(landscape(bough),1.);return;
    }
    if(pondInfo.w<0.){
        // Only geometry above water can reach its mirror image. The reduced
        // pass shades silhouettes and emitters without sampling its own target.
        if(material==14||position.y<pondInfo.z)discard;
        vec3 dye=material==16?vec3(.98,.82,.79):tint;
        vec3 lit=dye*(mix(vec3(.19,.21,.49),vec3(.36,.21,.48),detail.w)
                     +vec3(.19,.24,.41)*max(dot(n,light),0.));
        if(detail.w>.0)lit=mix(lit,dye*(vec3(.49,.167,.208)+vec3(.703,.361,.206)*max(dot(n,light),0.)),detail.w);
        if(material==9)lit=tint*1.26;
        if(material==10||material==17)lit=mix(lit,tint,.14);
        finalColor=vec4(mix(lit,mix(vec3(.179,.112,.373),vec3(.649,.213,.23),detail.w),.75*smoothstep(4.,63.,dist)),1.);
        return;
    }
    vec3 color=tint;
    float rough=.74, spec=.035;
    bool actor=material<=5||material==16||material==18||material==19||material==20;
    if(material==18)color=texture(expressions,seam,-.45).rgb;
    if(material==19){
        vec4 fabric=texture(uniforms,seam,-.3);
        color=mix(tint,fabric.rgb,fabric.a);
    }
    float visibility=shadow3(n);
    if(material==14){
        finalColor=vec4(landscape(pondColor(v,visibility)),1.);return;
    }
    if(material==6||material==7||material==8||material==11||material==12||material==13||material==3||material==4){
        int idx=material==6?0:material==7?1:material==8?2:material==11?3:material==12?4:material==13?5:material==3?6:7;
        vec3 a=abs(n);
        vec3 tu=a.y>max(a.x,a.z)?vec3(1,0,0):(a.x>a.z?vec3(0,0,1):vec3(1,0,0));
        vec3 tv=a.y>max(a.x,a.z)?vec3(0,0,1):vec3(0,1,0);
        vec2 st=actor?seam:vec2(dot(position,tu),dot(position,tv));
        st/=actor?.43:idx==0?1.62:idx==2?2.75:idx==4?2.46:idx==5?1.48:3.09;
        vec2 tile=vec2(idx%4,idx/4);
        vec2 uv=(tile+.002+.996*fract(st))*vec2(.25,.5);
        vec2 grad=vec2(.25,.5)*exp2((2.-quality.x)*.72);
        vec2 dx=dFdx(st)*grad,dy=dFdy(st)*grad;
        vec3 dye=textureGrad(albedo,uv,dx,dy).rgb*1.917;
        color*=mix(vec3(1.),dye,actor?.18:1.);
        if(quality.w>.5){
            vec3 data=textureGrad(surface,uv,dx,dy).rgb;
            vec2 slope=(data.rg*2.-1.)*(actor?.11:idx==4?.92:.65);
            n=normalize(n+tu*slope.x+tv*slope.y);
            rough=clamp(data.b,.15,1.);spec=actor?.035:.112;
        }
    }
    float ndl=dot(n,light);
    float rim=pow(max(0.,1.-dot(n,v)),3.);
    float lit=actor?(.18+.82*smoothstep(-.14,.095,ndl)):(.23+.77*max(0.,ndl));
    float occ=1.;
    if(!actor&&quality.y>=0.&&n.y>.42&&position.y<4.38){
        for(int i=0;i<10;i++){
            vec4 foot=contacts[i];
            vec2 d=position.xz-foot.xz;
            occ*=1.-foot.w*max(0.,1.-abs(position.y-foot.y)*2.)*exp(-dot(d,d)*5.6);
        }
    }
    bool examining=shadowInfo.z>.5;
    vec3 ambient=mix(vec3(.177,.182,.408),vec3(.428,.195,.258),detail.w);
    vec3 sun=mix(vec3(.132,.22,.44),vec3(.619,.291,.136),detail.w);
    float warm=examining?0.:lanterns(position,n);
    vec3 bounce=vec3(.038,.025,.11)*(.55+.45*sat(n.y+.4));
    if(actor){
        // A soft portrait key separates the uniforms from the dark wood.
        ambient=examining?vec3(.644,.622,.803):vec3(.487,.45,.692);
        sun=examining?vec3(.372,.365,.255):vec3(.349,.361,.31);
        bounce=vec3(.012,.008,.034);
        visibility=mix(.66,1.,visibility);
    }
    if(material==1){ambient=vec3(.780,.681,.750);sun=vec3(.169,.253,.209);warm*=.21;}
    if(material==3&&color.b<.51){
        float edge=pow(1.-sat(dot(n,v)),1.45);
        bounce+=vec3(.04,.036,.085)*lit+vec3(.074,.094,.207)*edge;
    }
    if(material==5){rough=.21;spec=.32;}
    if(!actor){
        // Pink light through gaps in the canopy; keep occluded trunks dark.
        float against=pow(sat(dot(-v,normalize(sunsetAxis))),6.);
        bounce+=detail.w*against*vec3(.089,.029,.012)*(.24+.76*visibility);
        if(material==10)bounce+=detail.w*vec3(.15,.022,.009)*sat(n.y+.52);
    }
    if(material==2){rough=.74;spec=.006;}
    vec3 shaded=color*(ambient+sun*visibility*lit+vec3(.96,.415,.154)*warm*(actor?.38:1.02))+bounce;
    float s=pow(sat(dot(n,normalize(v+light))),mix(82.,8.,rough));
    shaded+=spec*s*visibility*vec3(.54,.64,1.);
    if(quality.w>.5)shaded+=rim*vec3(.29,.38,.87)*(actor?.31:.094);
    if(material==6){
        // The lacquer reflects the blue sky along the grain. A different
        // response on upright rails keeps the posts distinct from the deck.
        float glaze=sat(n.y)*(.24+.76*pow(1.-sat(v.y),2.));
        shaded+=vec3(.063,.057,.21)*glaze*(.53+.47*visibility);
        shaded+=vec3(.16,.037,.009)*warm;
    }
    if(material==2){
        // Keep the artwork's midtones across each sculpted section.
        vec3 key=mix(vec3(.69,.65,.79),vec3(1.04,1.01,1.055),.3+.7*lit*visibility);
        shaded=color*(key+vec3(.19,.082,.032)*warm)+vec3(.044,.049,.095)*rim;
        if(material==2 && seam.y>=2. && seam.y<=3. && abs(seam.x)<1.01){
            float edge=abs(seam.x);
            float aa=clamp(fwidth(edge),.003,.24);
            float u=seam.y-2.;
            float ridge=seam.x+.095*sin(13.*u+tint.r*17.);
            float shine=1.-smoothstep(.041,.089+aa,abs(u-.28-.064*ridge*ridge));
            float thread=1.-smoothstep(.014,.029+aa,abs(ridge+.41));
            float stroke=1.-smoothstep(.043,.11+aa,abs(ridge-.27));
            shaded*=.91+.13*smoothstep(-.13,.012,ndl)+.09*stroke;
            shaded+=shine*vec3(.084,.057,.097)*smoothstep(.08,.34,1.-edge);
            shaded*=1.-(.34*smoothstep(.91-aa,.998,edge)+.27*thread)*(1.-smoothstep(.08,.24,aa));
        }
    }
    if(material==16){
        vec3 base=texture(expressions,seam,-.45).rgb;
        vec3 blink=texture(expressions,seam+vec2(0,.125)).rgb;
        vec3 mouth=texture(expressions,seam+vec2(0,.25)).rgb;
        vec3 both=texture(expressions,seam+vec2(0,.375)).rgb;
        vec3 face=mix(mix(base,blink,tint.r),mix(mouth,both,tint.r),tint.g);
        vec2 p=vec2(fract(2.*seam.x),seam.y*8.)*256.-vec2(128.5,144.5);
        // Keep the lash line and pupils distinct when the entire eye is
        // only a few pixels wide. Follow both expression blend weights.
        float eyes=(1.-smoothstep(6.,12.,abs(p.y+2.)))*
                   smoothstep(6.,14.,abs(p.x))*(1.-smoothstep(35.,42.,abs(p.x)));
        float ink=(1.-smoothstep(.24,.57,dot(face,vec3(.25,.58,.17))))*eyes;
        face=mix(face,face*vec3(.84,.77,.87),ink);
        vec3 cheek=seam.x>.5?vec3(.9,.804,.812):vec3(.889,.737,.713);
        color=mix(cheek,face,tint.b*(1.-smoothstep(43.,48.,abs(p.x))));
    }
    if(material==16||material==18||material==19){
        // These painted materials already contain the key cel shadows.
        vec3 key=mix(vec3(.907,.874,.933),vec3(.998,.986,.994),lit*visibility);
        shaded=color*(key+vec3(.046,.019,.007)*warm);
        if(material==16||material==19)shaded*=.962;
        shaded*=1.-.28*smoothstep(.78,.98,rim);
    }else if(actor && material!=5)shaded*=1.-.54*smoothstep(.51,.88,rim);
    if(actor && (material==3 || material==4) && color.b<.54){
        // Dark pleats and trousers share the ink of the front atlas.
        float band=smoothstep(-.09,.065,ndl)*visibility;
        shaded=color*(.79+.27*band)+vec3(.012,.011,.019)*band;
        shaded*=1.-.46*smoothstep(.39,.85,rim);
    }
    if(actor && detail.w>0. && material!=0){
        float edge=pow(1.-sat(dot(n,v)),2.)*sat(.18+dot(n,light));
        shaded+=vec3(.65,.22,.083)*edge*detail.w;
    }
    if(material==20){
        float edge=(tint.g>.78?.549:.565)+.41*abs(seam.x);
        float jaw=smoothstep(edge-.004,edge+.002,seam.y);
        shaded=mix(tint,tint*vec3(.74,.56,.66),jaw);
        shaded*=mix(.9,1.,visibility*lit);
        shaded*=1.-.55*smoothstep(.55,.92,rim);
    }
    if(material==9)shaded=tint*(1.03+.038*detail.z);
    if(material==0)shaded=tint;
    // Preserve cool ambient shadow on unlit timber behind the speakers.
    if(material==6 && n.y<.72)shaded+=vec3(.006,.011,.038)*(1.-sat(warm));
    if(material==10 && color.r>color.g*1.05 && position.y>1.35){
        vec2 uv=position.xy+position.z*vec2(.45,.63);
        float petals=noise(uv*15.)*.62+.38*noise(uv*25.);
        float mask=1.-smoothstep(.052,.18,length(fwidth(uv)));
        float bloom=smoothstep(.42,.68,petals);
        shaded=mix(shaded,shaded*(.61+.68*bloom)+vec3(.219,.085,.17)*bloom,mask);
        shaded+=vec3(.118,.071,.157)*rim;
        shaded+=vec3(.122,.04,.089)*smoothstep(.32,.8,bloom);
        float flecks=noise(uv*47.+noise(uv*17.)*2.);
        float lightPetals=smoothstep(.56,.74,flecks)*mask;
        shaded+=lightPetals*mix(vec3(.198,.113,.165),vec3(.32,.121,.061),detail.w);
        shaded*=mix(vec3(1.),vec3(1.07,.88,.72),detail.w);
    }
    if(!actor && detail.w>.0 && material!=9 && material!=17){
        vec3 sunDir=normalize(sunsetAxis);
        float angle=length(v+sunDir);
        float haze=1.-exp(-.043*dist);
        shaded+=vec3(.579,.225,.073)*haze*exp(-4.1*angle)*detail.w;
    }
    if(!actor && shadowInfo.w<.5 && (material==6||material==12) && n.y>.72 && v.z>.49){
        // Keep the reflection broken up by the world-space paving grain.
        // The distant pavement catches the sky; nearby stones stay dark.
        float grain=noise(position.xz*vec2(5.,28.));
        float wet=mix(.31,1.,smoothstep(.26,.68,grain+.22*noise(position.xz*2.)));
        float skyLight=(.31+.69*visibility)*smoothstep(.49,.92,v.z);
        vec3 sunDir=normalize(sunsetAxis);
        float across=v.x+sunDir.x+.048*(grain-.5);
        float track=exp(-83.*across*across-24.*pow(abs(v.y-sunDir.y),2.));
        track*=1.-smoothstep(.26,.42,v.y);
        float moonAcross=v.x-.188+.034*(grain-.5);
        float silver=exp(-155.*moonAcross*moonAcross-142.*pow(abs(v.y-.198),2.));
        vec3 gleam=mix(vec3(.35,.48,.82)*silver,vec3(.94,.65,.32)*track,detail.w);
        shaded+=gleam*skyLight*wet;
    }
    if(material==17){
        float translucency=.68+.3*visibility*abs(ndl);
        shaded=color*vec3(.92,.79,1.)*translucency+vec3(.36,.15,.046)*warm
               +vec3(.22,.156,.2)*rim;
    }
    vec3 mist=mix(vec3(.113,.098,.334),vec3(.486,.167,.209),detail.w);
    if(!actor && material!=9 && material!=17){
        // Indigo in deep shade, warm key light along the open axis.
        float side=smoothstep(.22,.82,abs(v.x));
        float ground=1.-smoothstep(.0,2.8,position.y);
        float shade=side*(.39+.61*ground)*(1.-.61*sat(warm));
        shaded*=mix(vec3(1.),vec3(.57,.53,.63),shade);
    }
    shaded=mix(shaded*occ,mist,smoothstep(4.,46.+5.*detail.x,dist)*.9);
    if(shadowInfo.w>.5 && dist>12. && v.y<.02){
        // The long lens looks over the pond: haze clears the skyline
        // between the branches and keeps the far bank below the moon.
        float haze=smoothstep(12.,22.,dist)*smoothstep(-.02,.085,-v.y);
        shaded=mix(shaded,sky(-v),haze);
    }
    finalColor=vec4(landscape(shaded),1.);
}
