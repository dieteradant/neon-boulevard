// All GLSL. SKY_FN is prepended to the programs that need sky or noise.
#pragma once

static const char* SKY_FN = R"(
uniform vec3 uSun; uniform float uTime;
float hash(vec2 p){ p=fract(p*vec2(123.34,456.21)); p+=dot(p,p+45.32); return fract(p.x*p.y); }
float noise(vec2 p){ vec2 i=floor(p),f=fract(p); f=f*f*(3.-2.*f); return mix(mix(hash(i),hash(i+vec2(1,0)),f.x),mix(hash(i+vec2(0,1)),hash(i+vec2(1,1)),f.x),f.y); }
float fbm(vec2 p){ float v=0.,a=.5; for(int i=0;i<5;i++){ v+=a*noise(p); p=p*2.03+vec2(17.1,9.2); a*=.5; } return v; }
float azim(vec3 d){ float a=dot(normalize(d.xz+vec2(1e-5)),vec2(.894,-.447))*.5+.5; return a*a; }  // the city glows on one side
vec3 horizon(vec3 d){ return mix(vec3(.021,.027,.038),vec3(.078,.054,.042),azim(d)); }
vec3 sky(vec3 d){
  float h=max(d.y,0.),s=max(dot(d,uSun),0.); vec3 hor=horizon(d);
  vec3 c=mix(hor,vec3(.013,.016,.030),smoothstep(0.,.34,h)); c=mix(c,vec3(.005,.007,.017),smoothstep(.25,.9,h));
  c+=vec3(.10,.12,.16)*pow(s,40.);
  if(d.y<0.) c=mix(hor*.5,vec3(.006,.006,.008),smoothstep(0.,.2,-d.y));
  return c;
})";

static const char* WORLD_VS = R"(
layout(location=0) in vec3 aPos; layout(location=1) in vec3 aNrm; layout(location=2) in vec2 aUV; layout(location=3) in vec3 aLM; layout(location=4) in vec4 aCol; layout(location=5) in vec2 aTM;
uniform mat4 uVP; uniform vec4 uClip;
out vec3 vPos,vNrm; out vec2 vUV; out vec3 vLM; out vec4 vCol; flat out vec2 vTM;
out float gl_ClipDistance[1];
void main(){ vPos=aPos; vNrm=aNrm; vUV=aUV; vLM=aLM; vCol=aCol; vTM=aTM; gl_Position=uVP*vec4(aPos,1.); gl_ClipDistance[0]=dot(vec4(aPos,1.),uClip); }
)";
// Sculpted bodies: bent by up to four bones, lit like the other moving things.
static const char* SKIN_VS = R"(
layout(location=0) in vec3 aPos; layout(location=1) in vec3 aNrm; layout(location=2) in vec4 aPaint; layout(location=3) in vec2 aTM; layout(location=4) in vec4 aBone; layout(location=5) in vec4 aW;
uniform mat4 uVP,uB[24]; uniform vec4 uClip; uniform vec3 uAmb[6],uAmb2[6],uTint; uniform vec2 uOct,uEnds;
out vec3 vPos,vNrm; out vec2 vUV; out vec3 vLM; out vec4 vCol; flat out vec2 vTM; out vec3 vRest,vRN; out vec4 vPaint;
out float gl_ClipDistance[1];
void main(){ mat4 M=uB[int(aBone.x)]*aW.x+uB[int(aBone.y)]*aW.y+uB[int(aBone.z)]*aW.z+uB[int(aBone.w)]*aW.w; vec4 P=M*vec4(aPos,1.); vec3 N=normalize(mat3(M)*aNrm),q=N*N;
  vPos=P.xyz; vNrm=N; vUV=vec2(0.); vLM=vec3(uOct,-1.); vTM=aTM; vRest=aPos; vRN=aNrm; vPaint=vec4(aPaint.yzw*uTint,aPaint.x);
  int ix=N.x>0.?0:1,iy=N.y>0.?2:3,iz=N.z>0.?4:5; vec3 am=uAmb[ix]*q.x+uAmb[iy]*q.y+uAmb[iz]*q.z; if(uEnds.x<1e5) am=mix(am,uAmb2[ix]*q.x+uAmb2[iy]*q.y+uAmb2[iz]*q.z,clamp((aPos.z-uEnds.x)/(uEnds.y-uEnds.x),0.,1.)); vec3 av=(uAmb[0]+uAmb[1]+uAmb[2]*1.4+uAmb[3]*.6+uAmb[4]+uAmb[5])/6.; am=am*.88+av*.42; vCol=vec4(am,0.); gl_Position=uVP*vec4(P.xyz,1.); gl_ClipDistance[0]=dot(vec4(P.xyz,1.),uClip); }
)";
// Shadow maps only need to know how far away things are; leaves and wire fences keep their holes.
static const char* DEPTH_VS = "layout(location=0) in vec3 aPos; layout(location=2) in vec2 aUV; layout(location=5) in vec2 aTM; uniform mat4 uVP; out vec2 vUV; flat out float vL; void main(){ vUV=aUV; vL=aTM.x; gl_Position=uVP*vec4(aPos,1.); }";
static const char* DEPTH_FS = "in vec2 vUV; flat in float vL; uniform sampler2DArray uTiles; void main(){ if(vL<999.5&&texture(uTiles,vec3(vUV,vL)).a<.25) discard; }";
static const char* DEPTH_SKIN_VS = "layout(location=0) in vec3 aPos; layout(location=4) in vec4 aBone; layout(location=5) in vec4 aW; uniform mat4 uVP,uB[24]; void main(){ vec4 p=vec4(aPos,1.); gl_Position=uVP*vec4((uB[int(aBone.x)]*p).xyz*aW.x+(uB[int(aBone.y)]*p).xyz*aW.y+(uB[int(aBone.z)]*p).xyz*aW.z+(uB[int(aBone.w)]*p).xyz*aW.w,1.); }";
static const char* WORLD_FS = R"(
#ifdef SKIN
in vec3 vRest,vRN; in vec4 vPaint; uniform float uCar; uniform vec4 uCoat; uniform mat4 uB[24]; uniform vec3 uCarEye; uniform vec4 uCab,uPlate,uBurn;
#endif
in vec3 vPos,vNrm; in vec2 vUV; in vec3 vLM; in vec4 vCol; flat in vec2 vTM; out vec4 oCol;
uniform sampler2DArray uTiles,uNorm,uSigns,uPosters,uLM,uLD; uniform sampler2D uRefl,uNoise;
uniform vec3 uEye; uniform vec2 uRes; uniform float uReflY; uniform int uReflOn,uBlend,uGun,uLite; uniform int uNL; uniform vec4 uLP[24]; uniform vec3 uLC[24];
// --- shadows of things that move, taken out of the baked light, and of the torch and the brightest flash
uniform sampler2DArrayShadow uShS,uShD; uniform sampler2DArray uShR; uniform samplerCubeShadow uCube; uniform int uShN,uHero,uTorch; uniform mat4 uShVP[5]; uniform vec4 uShP[4],uShK[4]; uniform vec3 uShC[4],uTorchP; uniform vec2 uCubeNF;
const vec2 DISC[12]=vec2[12](vec2(-.326,-.406),vec2(-.840,-.074),vec2(-.696,.457),vec2(-.203,.621),vec2(.962,-.195),vec2(.473,-.480),vec2(.519,.767),vec2(.185,-.893),vec2(.507,.064),vec2(.896,.412),vec2(-.322,-.933),vec2(-.792,-.598));
mat2 spin(){ float a=6.2832*fract(52.9829189*fract(dot(gl_FragCoord.xy,vec2(.06711056,.00583715)))); return mat2(cos(a),sin(a),-sin(a),cos(a)); }
vec3 shadeTake(vec3 p, vec3 n){ vec3 take=vec3(0.); mat2 R=spin();
  for(int i=0;i<uShN;i++){ vec3 L=uShP[i].xyz-p; float d2=dot(L,L),r=uShP[i].w; if(d2>r*r) continue; float nl=dot(n,L)*inversesqrt(d2); if(nl<=0.) continue;
    vec4 q=uShVP[i]*vec4(p+n*.02,1.); if(q.w<.1) continue; vec3 s=q.xyz/q.w; float edge=max(abs(s.x),abs(s.y)); if(edge>1.) continue; s=s*.5+.5; float nr=uShK[i].z,zb=0.,nb=0.,rad=min(uShK[i].y/(uShK[i].x*q.w)*.35+.002,.05);
    for(int j=0;j<8;j++){ float z=texture(uShR,vec3(s.xy+R*DISC[j]*rad,float(i))).r; if(z<s.z-.00002){ zb+=nr*r/(r-z*(r-nr)); nb+=1.; } } if(nb==0.) continue; zb/=nb;
    float pen=clamp(uShK[i].y*(q.w-zb)/zb/(2.*uShK[i].x*q.w),.0011,.045),lit=0.; for(int j=0;j<12;j++) lit+=texture(uShD,vec4(s.xy+R*DISC[j]*pen,float(i),s.z-.00003)); float occ=1.-lit/12.; if(occ<=0.) continue;
    float st=0.; for(int j=0;j<4;j++) st+=texture(uShS,vec4(s.xy+DISC[j*2]*.0016,float(i),s.z-.00004)); float k=d2/(r*r); k=1.-k*k; take+=uShC[i]*(nl*k*k/(d2+.6)*occ*st*.25*uShK[i].w*smoothstep(1.,.88,edge)); }
  return take; }
uniform sampler2D uRain; uniform float uWet;
float openSky(vec3 p){ vec2 uv=(p.xz-vec2(10.,0.))/160.+.5; float s=0.; for(int j=0;j<4;j++) s+=step(80.-92.*texture(uRain,uv+DISC[j*3]*.0011).r,p.y+.12); return s*.25*uWet; }
vec2 ripples(vec2 p){ vec2 n=vec2(0.); for(int k=0;k<3;k++){ float f=float(k); vec2 q=p*(2.3+1.1*f)+f*7.3,i=floor(q),c=fract(q)-.5; float h=hash(i+f*3.1),T=uTime*(1.1+.7*h)+h*9.,e=fract(T); vec2 d=c-(vec2(hash(i+floor(T)*1.7),hash(i.yx+floor(T)*2.3))-.5)*.44; float r=length(d),w=(r-e*.40)*42.; n+=d/max(r,1e-3)*sin(clamp(w,-6.2832,6.2832))*(1.-e)*(1.-e)*smoothstep(.40,.26,r); } return n; }
float heroLit(vec3 v){ vec3 a=abs(v); float z=max(a.x,max(a.y,a.z)),n=uCubeNF.x,f=uCubeNF.y; float d=((f+n)/(f-n)-2.*f*n/((f-n)*max(z-.03-.012*z,n)))*.5+.5; vec3 u=normalize(cross(v,a.y>a.x?vec3(1.,0.,0.):vec3(0.,1.,0.))),w=normalize(cross(v,u)); mat2 R=spin(); float s=0.; for(int j=0;j<8;j++){ vec2 o=R*DISC[j]*.022*z; s+=texture(uCube,vec4(v+u*o.x+w*o.y,d)); } return s/8.; }
// Beam of a cheap torch: bright spot, dim rim, the faint rings a pressed reflector makes. rgb light, already shadowed.
vec3 torchLight(vec3 p, vec3 n){ vec4 q=uShVP[4]*vec4(p+n*.015,1.); if(q.w<.1) return vec3(0.); vec3 s=q.xyz/q.w; float r=length(s.xy); if(r>.98) return vec3(0.); float b=exp(-r*r*7.)*1.4+.30*smoothstep(.94,.50,r); b*=1.+.10*sin(r*26.)*smoothstep(.1,.3,r); vec3 uv=s*.5+.5; mat2 R=spin(); float l=0.; for(int j=0;j<12;j++) l+=texture(uShS,vec4(uv.xy+R*DISC[j]*.0019,4.,uv.z-.00006)); vec3 d=uTorchP-p; return vec3(1.,.90,.72)*(74.*b*l/12./(dot(d,d)*.45+14.)*smoothstep(32.,18.,q.w)); }
float box(vec2 p, vec2 c, vec2 h){ vec2 d=abs(p-c)-h; return step(max(d.x,d.y),0.); }
vec3 pal(float t){ return .5+.5*cos(6.2832*(t+vec3(0.,.33,.67))); }
float segd(vec2 p, vec2 a, vec2 b){ vec2 d=b-a; return length(p-a-d*clamp(dot(p-a,d)/dot(d,d),0.,1.)); }
// Tonight: Laser Cop 3, three shots of it. p: 2.39 wide, 1 high, y up. Light in, graded in film().
float soft(float a, float b, float x){ return smoothstep(a,b,x); }
float blend(float a, float b, float k){ float h=clamp(.5+.5*(b-a)/k,0.,1.); return mix(b,a,h)-k*h*(1.-h); }
vec3 filmCity(vec2 p, float T){ // the saucer comes down through lit cloud over the city
  vec2 sh=vec2(1.32+.16*sin(T*.21),.72-.012*T+.008*sin(T*1.3)),q=p-sh; float cl=fbm(p*vec2(1.7,3.6)+vec2(T*.035,3.)),c2=fbm(p*vec2(4.6,8.5)+vec2(-T*.05,cl*2.)),dense=soft(.36,.86,cl*.75+c2*.45);
  vec3 c=mix(vec3(.105,.058,.034),vec3(.007,.011,.020),soft(.16,.70,p.y)); c=mix(c,vec3(.022,.026,.034),dense*soft(.30,.75,p.y)); float d=length(q*vec2(.9,1.9)); c+=vec3(.16,.36,.44)*exp(-d*4.4)*(.10+1.5*dense*c2);
  float w=.040+max(-q.y,0.)*.24,b=soft(w*1.35,0.,abs(q.x))*step(q.y,0.)*(.35+1.0*fbm(vec2(q.x*7.,p.y*3.5+T*.35))); c+=b*vec3(.22,.46,.50)*mix(.25,.95,soft(-.7,0.,q.y));
  for(int i=0;i<5;i++){ float f=float(i),z=1.+f*.8,x=(p.x+T*.008*z)*(6.4-.55*f)+f*17.3,id=floor(x),fr=fract(x),r1=hash(vec2(id,f+3.)),r2=hash(vec2(id,f+9.)),r3=hash(vec2(id,f+21.)); float h=.21-.030*f+(.30-.035*f)*pow(r1,2.4),gap=.02+.13*r2; float e=.0022;
    float in1=soft(gap,gap+.012,fr)*soft(1.-gap*.4,.988-gap*.4,fr); float st=step(.45,r3)*(.05+.10*r2),top=h-st*step(abs(fr-.5-.1*(r2-.5)),.5-gap-.13)*0.; float up=soft(gap+.13,gap+.142,fr)*soft(1.-gap*.4-.15,.988-gap*.4-.15,fr); float hh=mix(h-.035-.03*r2,h,up*step(.4,r3)+step(r3,.4)); hh-=(1.-in1)*.11; float mast=step(.72,r2)*soft(.018,.010,abs(fr-.5))*.055; float m=soft(hh+mast+e,hh+mast-e,p.y);
    vec3 bc=mix(vec3(.040,.026,.019),vec3(.0024,.0024,.0032),soft(0.,3.0,f)); vec2 g=vec2(fr*(13.+1.*f),p.y*(118.-15.*f)),gi=floor(g),gf=fract(g); float floors=step(.70,hash(vec2(gi.y,id*3.+f)))*.30,lit=step(.90-.22*r3*step(.5,r1)-floors,hash(gi+vec2(id*7.,f*3.)))*soft(.10,.35,gf.x)*soft(.90,.65,gf.x)*soft(.20,.45,gf.y)*soft(.90,.60,gf.y)*soft(hh-.006,hh-.016,p.y)*in1*(.35+.9*hash(gi+id*5.)); bc+=lit*mix(vec3(.50,.27,.09),vec3(.26,.32,.30),step(.72,hash(gi.yy+id)))*(.10+.13*f);
    float under=exp(-pow((p.x-sh.x)*4.2,2.)); bc+=vec3(.16,.35,.38)*under*(.55*soft(hh-.05,hh,p.y)+.07); c=mix(c,bc,m); c=mix(c,vec3(.070,.038,.022)*(1.+vec3(.4,1.6,2.2)*under),m*(.42-.105*f)*soft(.42,.05,p.y)); }
  float r=.265,bulge=.034*sqrt(max(1.-pow(q.x/r,2.),0.)),hull=soft(.003,-.003,abs(q.y)-bulge),dome=soft(.004,-.004,length((q-vec2(0.,.014))*vec2(1.,1.45))-.078)*step(0.,q.y); vec3 hc=mix(vec3(.007,.008,.010),vec3(.15,.30,.33),soft(.002,-.032,q.y))*(.55+.9*noise(vec2(q.x*70.,3.))); hc*=1.-.5*soft(.42,.5,abs(fract(q.x*38.)-.5)); hc+=vec3(.030,.040,.050)*soft(.010,.032,q.y)*soft(.20,.0,abs(q.x+.07));
  hc=mix(hc,vec3(.006,.007,.009)+vec3(.05,.07,.08)*soft(.035,.0,length((q-vec2(-.028,.050))*vec2(1.,1.6))),dome*(1.-hull)); c=mix(c,hc,max(hull,dome));
  float a=q.x/r; if(abs(a)<.97){ float u=asin(a)*3.4+T*.7,l=fract(u)-.5; c+=vec3(1.3,.92,.46)*(exp(-l*l*90.)*exp(-pow((q.y+.004)/.0050,2.))+.10*exp(-l*l*14.)*exp(-pow((q.y+.004)/.016,2.)))*sqrt(1.-a*a); } return c; }
vec3 filmMan(vec2 p, float T){ // a man in a long coat comes out of the fog of an alley
  vec2 L=vec2(1.36,.46); float n=fbm(p*vec2(1.5,2.4)+vec2(-T*.06,T*.02)),n2=fbm(p*vec2(3.8,5.2)+vec2(-T*.10,n*1.6)),d=length((p-L)*vec2(1.,.9)); vec2 l=p-L;
  vec3 fog=vec3(.27,.33,.36)*exp(-d*3.0)*(.40+1.1*n2)+vec3(.50,.55,.54)*exp(-pow(length(p-vec2(1.50,.66)),2.)*160.)+vec3(.09,.12,.13)*exp(-length(p-vec2(1.50,.66))*5.),c=fog;
  float ax=max(abs(l.x)-.0,.02),dep=.34/ax; float wall=soft(.30,.36,abs(l.x)+.0*n); vec2 br=vec2(dep*7.,l.y/ax*9.); br.x+=.5*mod(floor(br.y),2.); vec2 fb=fract(br),wd=vec2(fwidth(dep*7.),fwidth(l.y/ax*9.)); float mort=soft(0.,.10+wd.x*2.,min(fb.x,1.-fb.x))*soft(0.,.16+wd.y*2.,min(fb.y,1.-fb.y)); float tone=.55+.7*hash(floor(br)+3.); vec3 wc=vec3(.030,.034,.036)*tone*(.35+.65*mort)*exp(-(abs(l.x)-.33)*3.4)*(.5+n);
  { float yy=l.y/ax; float win=step(abs(fract(dep*1.1)-.5),.16)*step(abs(yy-.42),.16); wc=mix(wc,vec3(.0015),win*.85); float pipe=soft(.020,.012,abs(fract(dep*.9+.31)-.5)); wc=mix(wc,vec3(.002)+vec3(.05,.06,.06)*soft(.006,.0,abs(fract(dep*.9+.31)-.507)),pipe); }
  c=mix(c,wc+fog*.10,wall); float gy=.30-p.y; if(gy>0.){ float gd=.10/(gy+.02),gx=l.x*gd; vec3 gc=vec3(.0035,.004,.0045)+vec3(.30,.35,.36)*exp(-abs(l.x)*5.5/(.4+gy*2.))*(.05+.9*pow(noise(vec2(p.x*22.,gd*55.))*.6+noise(vec2(p.x*60.,gd*140.))*.4,2.6)); c=mix(c,gc,soft(0.,.05,gy)*(1.-.0*gx)); }
  float k=1.+T*.030; vec2 q=(p-vec2(1.13+.006*T,.085))/k; float st=sin(T*3.4),bob=.004*abs(st); q.y-=bob; float sw=.008*sin(q.y*16.-T*3.4)*soft(.34,.08,q.y); vec2 u=vec2(q.x+sw,q.y);
  float legs=min(segd(q,vec2(-.020+.022*st,.0),vec2(-.022,.20))-.0165,segd(q,vec2(.024-.022*st,.0+.012*max(st,0.)),vec2(.022,.20))-.0165); legs=min(legs,min(segd(q,vec2(-.022+.022*st,-.012),vec2(-.032+.022*st,-.014))-.012,segd(q,vec2(.026-.022*st,-.012+.012*max(st,0.)),vec2(.038-.022*st,-.014+.012*max(st,0.)))-.012));
  float hw=mix(.092,.058,soft(.10,.30,u.y))+.018*soft(.30,.42,u.y),coat=max(abs(u.x+.004)-hw,max(.105+.010*sin(u.x*34.)-u.y,u.y-.45))-.004; coat=blend(coat,segd(q,vec2(-.056,.438),vec2(.056,.438))-.026,.020); float arm=min(segd(q,vec2(-.074,.425),vec2(-.092,.315))-.0205,segd(q,vec2(-.092,.315),vec2(-.066,.225))-.0185); arm=min(arm,min(segd(q,vec2(.074,.425),vec2(.094,.315))-.0205,segd(q,vec2(.094,.315),vec2(.068,.225))-.0185)); float m=blend(coat,arm,.012);
  m=blend(m,segd(q,vec2(0.,.45),vec2(.001,.490))-.020,.018); m=min(m,max(abs(q.x)-.040+.9*(q.y-.462),abs(q.y-.476)-.020)); m=min(m,length((q-vec2(.002,.519))*vec2(1.20,.92))-.0305); float hb=q.y-.541+.55*q.x*q.x*4.; m=min(m,length(vec2(max(abs(q.x)-.050,0.),hb))-.0055); m=min(m,max(abs(q.x-.001)-.034+.16*(q.y-.541),max(.540-q.y,q.y-.583-.010*cos(q.x*90.)))); m=min(m,legs);
  float body=soft(.004,-.003,m*k); vec3 fig=vec3(.0022,.0024,.0030)+vec3(.20,.24,.25)*soft(-.0085,-.001,m)*soft(-.03,.07,q.x)*(.4+.8*noise(q*vec2(40.,90.)))+vec3(.030,.036,.038)*soft(-.0060,-.001,m); fig+=vec3(.010)*soft(.004,.0,abs(q.x-.012-.02*q.y))*step(q.y,.42)*step(.12,q.y); c=mix(c,fig,body); c+=vec3(.55,.24,.06)*exp(-pow(length(q-vec2(.026,.508))/.0040,2.))*(.6+.4*sin(T*1.7));
  float low=soft(.36,.02,p.y)*soft(.30,.70,n2+.25*n)*(1.-wall*.6); c=mix(c,vec3(.075,.092,.100)*(.3+1.2*exp(-abs(l.x)*3.)),.62*low); return c; }
vec3 filmRoad(vec2 p, float T){ // from the driver's seat on a wet freeway at night
  vec2 v=vec2(1.08+.03*sin(T*.4),.53),q=p-v; vec3 c=mix(vec3(.030,.017,.010),vec3(.002,.003,.007),soft(.0,.34,q.y)); float dn=max(-q.y,.0001),edge=abs(q.x+.10*dn)/dn; { float x=p.x*7.,id=floor(x); float h=.018+.075*pow(hash(vec2(id,4.)),2.)*(1.-.3*step(abs(q.x),.25)); vec2 g=vec2(fract(x)*7.,q.y*230.); float m=soft(h+.002,h-.002,q.y)*step(0.,q.y); c=mix(c,vec3(.004,.0035,.004)+step(.84,hash(floor(g)+id*3.))*soft(.1,.4,fract(g.x))*soft(.9,.6,fract(g.x))*vec3(.11,.065,.025),m); }
  if(q.y<0.){ float z=.09/dn,on=soft(4.35,4.25,edge); c=vec3(.0022,.0022,.0026)+vec3(.060,.030,.010)*exp(-edge*.9)*soft(.0,.12,dn)*.6; float wet=.5+noise(vec2(p.x*26.,z*40.+T*30.)); c+=vec3(.050,.026,.009)*exp(-dn*9.)*wet*on; float lx=(q.x+.10*dn)/dn,ln=abs(fract(lx/2.1+.5)-.5)*2.1; c+=vec3(.120,.116,.10)*soft(.075,.035,ln)*soft(.35,.42,fract(z*1.6+T*2.6))*soft(3.2,3.0,edge)*soft(.02,.10,dn); c+=vec3(.10,.075,.03)*soft(.06,.03,abs(edge-4.15))*soft(.01,.08,dn); c*=mix(.35,1.,on); float rail=soft(.0,.01,edge-4.9)*soft(5.4,5.2,edge); c+=vec3(.022,.018,.013)*rail; }
  c+=vec3(.105,.050,.017)*exp(-abs(q.y)*13.)*exp(-abs(q.x)*1.4);
  for(int i=0;i<34;i++){ float f=float(i),sd=mod(f,2.)*2.-1.,k=floor(f/2.); vec3 col; vec2 o; float ph; if(i<16){ ph=fract(k/8.+T*.10+.03*sd); o=vec2(sd*1.55-.05,.80); col=vec3(.95,.40,.075); } else if(i<26){ float kk=k-8.; ph=fract(kk/5.+.13*hash(vec2(kk,1.))+T*.17); o=vec2(-.78-.36*step(.5,hash(vec2(kk,3.)))+sd*.085,-.235); col=vec3(1.05,.93,.72)*1.25; } else { float kk=k-13.; ph=.42+.42*hash(vec2(kk,7.))+.07*sin(T*.5+kk*2.4); o=vec2(.10+.62*step(.5,hash(vec2(kk,5.)))+sd*.075,-.200); col=vec3(.85,.022,.008); }
    float z=pow(ph,3.4)*1.25; vec2 at=v+o*z; float R=.0035+.044*z,r=length(p-at),disc=soft(R,R*.82,r)*(.62+.38*soft(R*.50,R*.95,r)); float fade=soft(.12,.35,ph)*soft(1.,.93,ph); c+=col*(disc*(.32+.20*soft(0.,.3,z))+.050*exp(-r*r/(R*R*7.)))*fade; float my=v.y-z*(i<16?.30:.20)-p.y; c+=col*.085*exp(-pow((p.x-at.x)/(R*1.5+.004),2.))*soft(0.,.03,my)*exp(-my*7.)*(.15+1.3*noise(vec2(p.x*40.,p.y*120.+T*12.)))*fade; }
  float dt=.150-.030*pow((p.x-1.0)*.9,2.),dash=soft(dt+.004,dt-.004,p.y); vec3 dc=vec3(.0014,.0013,.0015)+vec3(.035,.016,.005)*soft(dt-.022,dt,p.y)*exp(-abs(p.x-1.08)*1.8); for(int g=0;g<2;g++){ vec2 e=p-vec2(.60+.20*float(g),.052); float r=length(e); dc+=vec3(.020,.075,.050)*soft(.070,.066,r)*soft(.052,.056,r)*step(.5,fract(atan(e.y,e.x)*4.8))*step(-.03,e.y)+vec3(.34,.10,.02)*soft(.003,.0015,segd(e,vec2(0.),vec2(cos(2.2-.5*float(g)+.03*sin(T)),sin(2.2-.5*float(g)+.03*sin(T)))*.05)); } c=mix(c,dc,dash);
  vec2 wh=p-vec2(.70,-.13); float R=length(wh),rim=soft(.021,.016,abs(R-.335)); c=mix(c,vec3(.0010)+vec3(.050,.023,.008)*soft(.009,.0,abs(R-.346))*soft(-.25,.35,wh.x)+vec3(.006,.012,.010)*soft(.010,.0,abs(R-.322)),rim); { vec2 m=p-vec2(1.30,.93); float mb=max(abs(m.x)-.17,abs(m.y)-.040)-.012; c=mix(c,vec3(.0015),soft(.003,-.003,mb)); c+=soft(.0,-.004,mb+.012)*(vec3(.006,.005,.006)+vec3(.55,.50,.40)*(exp(-pow(length(m-vec2(-.045,-.008))/.010,2.))+exp(-pow(length(m-vec2(-.005,-.008))/.010,2.)))); } return c; }
vec3 film(float T, vec2 p, float t){
  float fr=floor(t*24.); p+=vec2(.0016*sin(fr*2.1),.0022*sin(fr*1.3)); vec3 c=T<11.?filmCity(p,T):T<20.?filmMan(p,T-11.):filmRoad(p,T-20.); vec2 q=p-vec2(1.195,.5);
  c*=1.75; c=c*(1.+c*.35)/(1.+c); c=mix(vec3(dot(c,vec3(.3,.55,.15))),c,.94); c+=vec3(.0040,.0046,.0060); c*=1.-.24*dot(q,q); c*=.86+.28*noise(p*vec2(620.,560.)+fr*17.); c*=.97+.03*sin(t*41.);
  c*=1.-.22*soft(.0018,.0,abs(p.x-2.39*hash(vec2(floor(fr/9.),3.))))*step(.72,hash(vec2(floor(fr/9.),4.))); return c*(1.-.6*step(.9985,noise(p*170.+hash(vec2(fr,2.))*900.))); }
vec4 ell(vec2 p, vec2 c, vec2 r){ vec2 q=(p-c)/r; float d=dot(q,q); return vec4(q,sqrt(max(0.,1.-d)),smoothstep(1.,.92,d)); }
// What a picture tube does to a picture: fine lines, darker corners, a little snow.
vec3 crt(vec3 c, vec2 uv, float t){ vec2 v=uv-.5,w=abs(v)*2.; float f=clamp(1.-fwidth(uv.y)*240.,0.,1.); float lum=dot(c,vec3(.3,.6,.1)); c=mix(vec3(lum),c,.82); c=pow(max(c,vec3(0.)),vec3(1.55))*1.5; c*=1.-.25*f*(.5+.5*cos(uv.y*1508.)); c*=1.-1.3*dot(v,v); c+=(hash(floor(uv*vec2(260.,200.))+floor(t*24.)*2.3)-.5)*.010; float r=length(max(w-vec2(.80,.76),0.)/vec2(.20,.24)); vec3 gl=vec3(.010,.012,.014)*(1.+1.6*smoothstep(.25,.0,abs(v.x+v.y*.6+.18))); return max(c+gl,vec3(0.))*smoothstep(1.,.93,r); }
vec3 screen(int k, vec2 uv, float t){
  vec2 p=uv; vec3 c=vec3(0.);
  if(k==0){ float n=hash(floor(uv*vec2(190.,140.))+floor(t*30.)*7.31),rl=smoothstep(.10,.0,abs(fract(uv.y*.7-t*.4)-.5)); return crt(vec3(n*(.45+.55*n)*(.75+.35*rl))*vec3(.82,.90,1.05),uv,t); }
  if(k==1){ // tonight: Laser Cop 3
    float T=mod(t,34.); p=vec2(uv.x*2.39,1.-uv.y);
    if(T<4.){ float n=4.-floor(T); vec2 q=p-vec2(1.195,.5); float r=length(q),a=atan(q.x,q.y)/6.2832; c=vec3(.42,.40,.34)*(a+.5<fract(T)?.42:.88)*(1.15-.5*dot(q,q)); c*=1.-.8*smoothstep(.009,.006,abs(r-.4))-.8*smoothstep(.007,.004,abs(r-.34)); c*=1.-.6*smoothstep(.005,.003,abs(q.x))-.6*smoothstep(.005,.003,abs(q.y));
      vec2 z=q+vec2(.004*sin(floor(t*18.)*2.1),.005*sin(floor(t*18.)*1.3)); float g=9.; if(n>3.5) g=min(segd(z,vec2(.05,-.2),vec2(.05,.2)),min(segd(z,vec2(.05,.2),vec2(-.12,-.07)),segd(z,vec2(-.12,-.07),vec2(.12,-.07)))); else if(n>2.5){ vec2 u=z-vec2(0.,.1),v=z+vec2(0.,.1); g=min(u.x<0.&&u.y<0.?9.:abs(length(u)-.1),v.x<0.&&v.y>0.?9.:abs(length(v)-.1)); } else if(n>1.5){ vec2 u=z-vec2(0.,.09); g=min(u.y<0.&&u.x<.05?9.:abs(length(u)-.11),min(segd(z,vec2(.092,.03),vec2(-.11,-.2)),segd(z,vec2(-.11,-.2),vec2(.12,-.2)))); } else g=min(segd(z,vec2(0.,-.2),vec2(0.,.2)),min(segd(z,vec2(0.,.2),vec2(-.07,.13)),segd(z,vec2(-.07,-.2),vec2(.07,-.2))));
      c*=1.-.88*smoothstep(.026,.020,g); float fr=floor(t*18.); c*=1.-.35*smoothstep(.0025,.0,abs(p.x-2.39*hash(vec2(fr,3.))))*step(.4,hash(vec2(fr,4.)))+.25*smoothstep(.002,.0,abs(p.x-.4-.01*sin(t*3.))); c*=1.-.7*step(.9988,hash(floor(p*150.)+fr)); return c*(.88+.24*hash(uv+t)); }
    return film(T-4.,p,t);
  }
  if(k==2){ p=floor(uv*vec2(96.,72.)); float sx=floor(mod(t*4.,24.)); sx=sx>12.?24.-sx:sx; vec2 q=p-vec2(6.+sx,10.); if(q.x>=0.&&q.y>=0.&&q.x<72.&&q.y<40.){ vec2 id=floor(q/vec2(9.,8.)),l=floor(mod(q,vec2(9.,8.))); vec2 m=vec2(abs(l.x-3.),l.y); float on=step(m.x,3.)*step(m.y,5.)*step(.35,hash(m+id.y*3.+floor(t*2.)*.0+11.)); c=pal(id.y*.17)*on; }
    c+=vec3(.3,1.,.3)*box(p,vec2(48.+30.*sin(t),66.),vec2(4.,1.)); c+=vec3(1.)*box(p,vec2(48.+30.*sin(floor(t)),66.-mod(t*60.,60.)),vec2(.6,2.)); return c*1.2; }
  if(k==3){ p=uv*2.-1.; float h=p.y+.05; if(h<0.){ c=mix(vec3(1.,.4,.6),vec3(.1,.1,.5),-h); c+=step(length(p-vec2(.3*sin(t*.3),-.35)),.22)*vec3(1.,.8,.2); } else { float z=1./h; float cx=p.x+.35*sin(t*.6)*(1.-h)*(1.-h); float s=step(.5,fract(z*.8+t*4.)); c=mix(vec3(.1,.5,.15),vec3(.15,.65,.2),s); float w=h*1.1+.05; if(abs(cx)<w*1.1) c=mix(vec3(.9,.1,.1),vec3(.95),s); if(abs(cx)<w) c=vec3(.28); if(abs(cx)<w*.04) c=mix(vec3(.28),vec3(1.),s); } c=mix(c,vec3(.9,.05,.1),box(p,vec2(.1*sin(t*.6),.72),vec2(.2,.09))); c=mix(c,vec3(.1),box(p,vec2(.1*sin(t*.6),.84),vec2(.22,.05))); return c; }
  if(k==4){ p=floor(uv*vec2(28.,21.)); vec2 l=fract(uv*vec2(28.,21.))-.5; float w=step(.62,hash(floor(p/2.)+3.))*step(.5,mod(p.x,2.)+mod(p.y,2.)); c=w*vec3(.15,.2,1.); if(w<.5) c+=step(length(l),.14)*vec3(1.,.8,.6); vec2 a=vec2(mod(t*5.,30.)-1.,10.); vec2 d=uv*vec2(28.,21.)-a-.5; c=mix(c,vec3(1.,.9,.1),step(length(d),.9)*(1.-step(0.,d.x)*step(abs(d.y),d.x*abs(sin(t*9.))))); d.x+=3.5; c=mix(c,vec3(1.,.2,.3),step(max(abs(d.x),abs(d.y)),.75)); return c*1.2; }
  if(k==5){ c=mix(vec3(.3,.1,.45),vec3(.9,.4,.2),uv.y); c=mix(c,vec3(.25,.15,.1),step(.8,uv.y)); for(int i=0;i<2;i++){ float s=float(i)*2.-1.; float x=.5+s*(.16+.06*sin(t*3.+s)); float j=max(0.,sin(t*2.3+s*2.))*.2; vec3 b=i==0?vec3(.95,.95,.95):vec3(.1,.2,.9); vec2 q=vec2(uv.x-x,uv.y+j); c=mix(c,b,box(q,vec2(0.,.62),vec2(.04,.1))); c=mix(c,vec3(.9,.65,.5),box(q,vec2(0.,.47),vec2(.026,.045))); c=mix(c,b*.6,box(q,vec2(-.02,.77),vec2(.015,.06))+box(q,vec2(.022,.77),vec2(.015,.06))); c=mix(c,vec3(.9,.65,.5),box(q,vec2(-s*.075*step(.3,sin(t*7.+s)),.58),vec2(.05,.016))); } c=mix(c,vec3(.9,.8,.1),box(uv,vec2(.25-.05*sin(t*.4),.08),vec2(.17,.025))+box(uv,vec2(.75,.08),vec2(.17+.0*t,.025))); return c; }
  if(k==6){ p=floor(vec2(uv.x*64.,uv.y*24.)); float r=p.y+floor(t*3.); float len=10.+45.*hash(vec2(r,1.)); float on=step(p.x,len)*step(.28,hash(vec2(p.x,r)))*step(.2,fract(uv.y*24.))*step(.15,fract(uv.x*64.)); return vec3(.02,.05,.03)+on*vec3(.2,1.,.4); }
  if(k==7){ // frosted glass over four bulbs a tile
    vec2 id=floor(uv*4.),l=fract(uv*4.); float b=floor(t*2.066),h=hash(id+b*3.7),e=smoothstep(.03,.045,min(min(l.x,1.-l.x),min(l.y,1.-l.y))),pulse=exp(-3.*fract(t*2.066)),on=step(.50,hash(id*1.7+b)); vec3 kc=h<.34?vec3(.95,.06,.20):h<.58?vec3(.95,.42,.08):h<.80?vec3(.08,.20,.95):vec3(.45,.08,.90); vec2 lc=abs(l-.5)-.21; float g=exp(-dot(lc,lc)*42.),wide=exp(-dot(l-.5,l-.5)*5.);
    float scuff=.72+.38*noise(uv*vec2(46.,52.)+id*3.)*noise(uv*vec2(170.,20.)); vec3 q=kc*(.10+.30*wide+.62*g)+vec3(1.,.85,.7)*g*g*.28; return e*scuff*mix(kc*.016+.004,q*(.62+.55*pulse),on)+(1.-e)*vec3(.004); }
  if(k==8){ // the late news: a reader in a dim studio, now and then a night shot of the city
    float cut=mod(t,23.); vec3 key=normalize(vec3(-.45,-.55,.75)); vec2 q=uv;
    if(cut<15.){ q.x+=.004*sin(t*.7); c=mix(vec3(.030,.055,.120),vec3(.120,.110,.135),smoothstep(0.,.75,q.y)); float hz=.34+.10*noise(vec2(q.x*7.,3.)); c=mix(c,vec3(.035,.045,.080),smoothstep(hz-.03,hz+.05,q.y)); for(int i=0;i<16;i++){ vec2 o=vec2(hash(vec2(float(i),1.7)),.42+.40*hash(vec2(float(i),4.1))); float rr=.020+.022*hash(vec2(float(i),8.3)); c+=mix(vec3(.55,.33,.12),vec3(.20,.30,.50),step(.66,hash(vec2(float(i),6.6))))*.42*smoothstep(rr,rr*.72,length((q-o)*vec2(1.33,1.))); } c*=.55+.6*smoothstep(.75,.1,length(q-vec2(.75,.3)));
      float nod=.006*sin(t*1.7)+.004*sin(t*4.3); vec2 h=vec2(.40+.008*sin(t*.9),.40+nod); vec2 bq=vec2((q.x-.40)/.31,(q.y-1.03)/.47); float bd=pow(abs(bq.x),2.8)+pow(abs(bq.y),2.8); vec4 b=vec4(bq,sqrt(max(0.,1.-min(1.,bd))),smoothstep(1.,.90,bd)); float weave=.9+.2*noise(q*vec2(160.,120.)); vec3 suit=vec3(.050,.055,.070)*weave*(.25+1.15*max(0.,dot(b.xyz,key))); suit*=1.-.55*smoothstep(.010,.0,abs(abs(q.x-.40)-(.052+.17*(q.y-.60)))); c=mix(c,suit,b.w);
      float vv=(q.y-.555)/.28,sw=.070*(1.-vv); float shirt=smoothstep(sw,sw-.008,abs(q.x-.40))*step(0.,vv)*step(vv,1.); c=mix(c,vec3(.62,.64,.68)*(.55+.45*max(0.,1.-abs(q.x-.37)*7.)),shirt); c=mix(c,vec3(.30,.035,.045)*(.7+.5*step(.5,fract((q.x+q.y)*30.))),smoothstep(.020+.012*vv,.014+.012*vv,abs(q.x-.40))*step(.02,vv)*step(vv,1.));
      vec4 nk=ell(q,h+vec2(0.,.15),vec2(.056,.082)); c=mix(c,vec3(.36,.20,.135)*(.10+.42*max(0.,dot(nk.xyz,key))),nk.w); vec4 hb=ell(q,h+vec2(0.,-.045),vec2(.112,.158)); c=mix(c,vec3(.040,.026,.018)*(.5+1.3*pow(max(0.,dot(hb.xyz,key)),2.))*(.7+.6*noise(q*vec2(90.,18.))),hb.w);
      vec4 fc=ell(q,h+vec2(0.,.012),vec2(.091,.143)); float l=max(0.,dot(fc.xyz,key)); vec3 sk=vec3(.56,.335,.235)*(.10+.98*l*l+.10*l)+vec3(.05,.015,.008)*fc.z; sk*=.90+.18*noise(q*vec2(70.,60.)); vec2 f=q-h; vec2 e=vec2(abs(f.x)-.036,f.y+.008); sk*=1.-.55*exp(-dot(e*vec2(38.,60.),e*vec2(38.,60.))); float blink=step(.03,fract(t*.27)); sk=mix(sk,vec3(.55,.53,.50)*(.3+.8*l),smoothstep(1.,.6,length(e*vec2(62.,150.)))*blink); sk=mix(sk,vec3(.02,.015,.015),smoothstep(1.,.6,length(e*vec2(150.,150.)))*blink); sk=mix(sk,vec3(.07,.04,.025),smoothstep(.007,.003,abs(f.y+.034+2.2*e.x*e.x))*step(abs(e.x),.021)*.85);
      sk*=1.-.35*smoothstep(.016,.0,abs(f.x-.012))*step(-.01,f.y)*step(f.y,.046); sk*=1.-.45*smoothstep(1.,.2,length((f-vec2(0.,.050))*vec2(55.,130.))); float mo=.004+.010*abs(sin(t*9.)*sin(t*3.7+1.)); vec2 m=f-vec2(0.,.080); sk=mix(sk,vec3(.36,.13,.11)*(.4+.8*l),smoothstep(1.,.7,length(m/vec2(.034,mo+.007)))); sk=mix(sk,vec3(.05,.01,.01),smoothstep(1.,.6,length(m/vec2(.026,mo)))); c=mix(c,sk,fc.w); vec4 fr=ell(q,h+vec2(-.018,-.118),vec2(.098,.052)); c=mix(c,vec3(.048,.031,.021)*(.6+1.2*max(0.,dot(fr.xyz,key)))*(.7+.6*noise(q*vec2(24.,90.))),fr.w); }
    else { vec2 v=q-vec2(.5+.02*t*.2,.46); float d=max(v.y,.001); c=mix(vec3(.020,.024,.045),vec3(.085,.060,.040),smoothstep(-.4,0.,v.y)); float col=floor(q.x*13.+.6),ht=.10+.30*hash(vec2(col,7.)); vec2 w=fract(vec2(q.x*13.+.6,q.y*26.)*vec2(4.,1.)); float in1=step(-ht,v.y)*step(v.y,0.); c=mix(c,vec3(.013,.012,.014),in1); c+=in1*step(.76,hash(floor(vec2(q.x*52.,q.y*26.))))*vec3(.50,.33,.14)*box(w,vec2(.5),vec2(.3,.28)); if(v.y>0.){ float z=.06/d,x=v.x*z*9.; c=vec3(.030,.028,.030)*(.7+.6*noise(vec2(x*2.,z*9.)))+vec3(.16,.11,.06)*exp(-abs(v.x)*9.)*exp(-d*7.); c+=vec3(.30,.28,.22)*smoothstep(.10,.05,abs(x))*step(.5,fract(z*2.2-t*.6)); c+=vec3(.20,.13,.06)*pow(noise(vec2(q.x*46.,q.y*5.)),4.)*exp(-d*4.); for(int i=0;i<5;i++){ float zz=fract(float(i)*.21+t*(i<3?.16:-.13)),y=.02+.5*zz*zz,s=(i<3?-1.:1.)*(.05+.42*zz*zz); float g=.0011*(1.+9.*zz); c+=(i<3?vec3(1.,.92,.75):vec3(1.,.05,.03))*g/(length((v-vec2(s,y))*vec2(1.,1.3))+.004)*.55; } } c*=1.+.0*w.x; }
    float bar=box(uv,vec2(.5,.855),vec2(.5,.062)); c=mix(c,mix(vec3(.30,.020,.020),vec3(.10,.008,.010),smoothstep(.79,.92,uv.y)),bar); c=mix(c,vec3(.70,.70,.68),box(uv,vec2(.085,.855),vec2(.060,.040))); c=mix(c,vec3(.30,.02,.02),box(uv,vec2(.085,.855),vec2(.040,.006))+box(uv,vec2(.060,.855),vec2(.006,.024))+box(uv,vec2(.110,.855),vec2(.006,.024))); float ln=floor((uv.y-.815)/.040),ly=fract((uv.y-.815)/.040); float wx=uv.x*62.+floor(t*.12)*17.+ln*9.; float ink=step(.30,hash(floor(vec2(wx/1.,ln+5.))))*step(.22,fract(wx))*step(.25,ly)*step(ly,.80)*step(.17,uv.x)*step(uv.x,ln<.5?.74:.58)*step(0.,ln)*step(ln,1.); c=mix(c,vec3(.72,.71,.68),ink*bar*.9);
    return crt(c,uv,t); }
  if(k==9){ float b=floor(t*3.); c=pal(hash(vec2(b,floor(uv.y*3.)))); vec2 q=abs(fract(uv*vec2(5.,3.)+vec2(t*.3,0.))-.5); return mix(c,vec3(1.,.95,.3),step(q.x+q.y,.32)); }
  { // a guard's camera, high in a corner: it switches between the platform and a corridor
    float w=floor(t/7.),cam=mod(w,2.); vec2 v=(uv-.5)*vec2(1.33,-1.); v*=1.+.22*dot(v,v); float pan=.16*sin(t*.35); vec3 ro=vec3(cam<.5?-2.6:0.,2.75,0.),rd=normalize(vec3(v.x*1.25+(cam<.5?.42:0.)+pan,v.y*1.15-.42,1.)); float W=cam<.5?3.4:1.5,tw=(rd.x>0.?W-ro.x:-W-ro.x)/(abs(rd.x)<1e-4?1e-4:rd.x),tf=rd.y<0.?-ro.y/rd.y:(3.1-ro.y)/max(rd.y,1e-4),te=(cam<.5?22.:13.)/rd.z,h=min(tw,min(tf,te)); vec3 q=ro+rd*h; float g;
    if(h==tf&&rd.y<0.){ vec2 k2=abs(fract(q.xz*1.25)-.5); g=.30*(.75+.4*hash(floor(q.xz*1.25)))*(1.-.5*smoothstep(.46,.5,max(k2.x,k2.y))); if(cam<.5) g*=1.+.9*smoothstep(.12,.08,abs(q.x-2.5)); g+=.35*exp(-abs(fract(q.z*.2)-.5)*9.)*exp(-abs(q.x)*.8); } else if(h==tf){ g=.12; vec2 lp=vec2(q.x,(fract(q.z*.2)-.5)*5.); g+=1.6*box(lp,vec2(0.),vec2(.24,.75)); } else if(h==tw){ vec2 k2=fract(vec2(q.z*3.+.5*floor(q.y*6.),q.y*6.)); g=.34*(1.-.35*step(k2.x,.05)-.35*step(k2.y,.10))*(q.y<1.1?.45:1.); g*=.6+.6*exp(-abs(fract(q.z*.2)-.5)*4.); if(cam>.5&&abs(fract(q.z*.25)-.5)<.12&&q.y<2.1) g=.10; } else g=.20;
    if(cam<.5) for(int i=0;i<3;i++){ vec2 b=vec2(.9,5.+float(i)*5.); vec2 a1=(b-.28-ro.xz)/rd.xz,a2=(b+.28-ro.xz)/rd.xz,n1=min(a1,a2),n2=max(a1,a2); float n0=max(n1.x,n1.y),f0=min(n2.x,n2.y); if(n0<f0&&n0>0.&&n0<h){ h=n0; q=ro+rd*h; g=(n1.x>n1.y?.20:.36)*(q.y<.9?.4:1.); } }
    float zp=mod(t*.9+w*3.,cam<.5?16.:11.)+2.,xp=cam<.5?-1.2+.4*sin(t*.3):.35*sin(t*.4),hp=(zp-ro.z)/rd.z; vec3 u=ro+rd*hp-vec3(xp,0.,0.); if(hp<h&&hp>0.){ float st=sin(t*5.5)*.15,hd=length((u.xy-vec2(.02,1.67))*vec2(1.15,.92))-.115,to=length(max(abs(u.xy-vec2(0.,1.16))-vec2(.10+.05*smoothstep(.8,1.4,u.y),.24),0.))-.11,lg=min(segd(u.xy,vec2(.08,.92),vec2(.09+st,.06)),segd(u.xy,vec2(-.08,.92),vec2(-.09-st,.06)))-.088,ar=min(segd(u.xy,vec2(.24,1.38),vec2(.31-st*.8,.88)),segd(u.xy,vec2(-.24,1.38),vec2(-.31-st*.8,.88)))-.062,bd=min(min(hd,to),min(lg,ar)); float sd=.030+.16*smoothstep(.0,-.10,bd)*(.45+.55*smoothstep(-.25,.25,-u.x)); if(hd<0.) sd=.16+.16*smoothstep(-.02,-.10,hd)*step(u.y,1.72); if(lg<to&&lg<ar&&u.y<.95) sd*=.6; g=mix(g,sd,smoothstep(.03,-.02,bd)); }
    if(cam<.5||cam>.5){ vec2 sh=q.xz-vec2(xp,zp); if(q.y<.02&&h>0.&&(h<hp||hp<0.||h>hp)) g*=1.-.5*exp(-dot(sh*vec2(2.6,1.6),sh*vec2(2.6,1.6))); }
    g*=exp(-h*.050)*.88; float roll=fract(uv.y*.8-t*.13); g*=1.+.16*smoothstep(.12,.0,abs(roll-.5)); g+=(hash(floor(uv*vec2(210.,160.))+floor(t*24.)*3.1)-.5)*.075; float sw=mod(t,7.); if(sw<.18) g=hash(floor(uv*vec2(140.,110.))+floor(t*40.))*.6; vec2 d=(uv-vec2(.06,.90))*vec2(46.,1.); float dg=step(.35,hash(floor(d)+floor(t)*step(12.,floor(d.x))+w))*step(.25,fract(d.x))*step(0.,d.x)*step(d.x,15.)*box(uv,vec2(.5,.92),vec2(.5,.016)); g=mix(g,.85,dg*.9); c=vec3(.74,.95,.86)*max(g,0.); c=mix(c,vec3(.9,.05,.03),smoothstep(.016,.010,length((uv-vec2(.92,.085))*vec2(1.33,1.)))*step(.5,fract(t*.8))); return crt(c,uv,t); }
}
// What a shiny thing in the street mirrors: dark house fronts, a few lit windows, sodium lamps, wet ground.
vec3 street(vec3 d){
  vec3 c=sky(d)*1.4; float a=atan(d.z,d.x),e=d.y,hb=a*2.9,hi=floor(hb),hf=smoothstep(.80,1.,fract(hb)),h=.30+.36*mix(hash(vec2(hi,5.)),hash(vec2(hi+1.,5.)),hf); vec3 w=vec3(.017,.014,.013)*(.7+.6*mix(hash(vec2(hi,9.)),hash(vec2(hi+1.,9.)),hf));
  vec2 g=vec2(a*17.,e*13.),f=abs(fract(g)-.5); w+=step(.84,hash(floor(g)))*smoothstep(.46,.10,f.x)*smoothstep(.48,.14,f.y)*vec3(.30,.18,.08)*(.3+.9*hash(floor(g)+7.))*step(.03,e);
  float la=fract(a*1.75+.2)-.5; w+=vec3(1.9,1.10,.36)*exp(-(la*la*160.+(e-.30)*(e-.30)*620.))+vec3(.16,.085,.03)*exp(-(la*la*22.+(e-.24)*(e-.24)*26.)); { float q=a*6.,qi=floor(q),qf=smoothstep(.35,.65,fract(q)); w+=vec3(.22,.16,.095)*smoothstep(.085,.02,abs(e-.055))*mix(step(.55,hash(vec2(qi,2.))),step(.55,hash(vec2(qi+1.,2.))),qf); }
  c=mix(w,c,smoothstep(h-.09,h+.07,e)); vec3 gr=vec3(.011,.010,.010)+vec3(.30,.17,.055)*exp(-la*la*200.)*smoothstep(-.75,-.05,e); return mix(gr,c,smoothstep(-.03,.01,e));
}
// The same street out of focus, for things that are not shiny.
vec3 streetSoft(vec3 d){ return mix(vec3(.018,.014,.011),mix(vec3(.078,.054,.034),vec3(.036,.038,.050),smoothstep(.05,.75,d.y)),smoothstep(-.4,.25,d.y)); }
// A lit room behind a facade window. p = point on the glass in metres, rd = ray into the room (x right, y down, z in).
vec3 room(vec2 p, vec2 size, vec3 rd, float h, bool office){
  float D=office?6.:3.2+1.5*h; vec3 o=vec3(p,0.), inv=1./(rd+vec3(1e-5)); vec3 t3=(step(0.,rd)*vec3(size,D)-o)*inv; float t=min(t3.x,min(t3.y,t3.z)); vec3 q=o+rd*t;
  vec3 wall=office?vec3(.42,.42,.40):mix(vec3(.45,.34,.20),mix(vec3(.24,.30,.25),vec3(.40,.22,.17),step(.5,fract(h*7.3))),step(.3,fract(h*3.7)));
  vec3 c; if(t==t3.y) c=rd.y>0.?vec3(.11,.075,.05):vec3(.55,.52,.46); else { c=wall*(t==t3.z?1.:.75); float f=q.y/size.y; if(t==t3.z){ float b=floor(q.x*1.3+h*9.); float ht=.55+.25*hash(vec2(b,h*31.)); if(f>ht) c*=.22; if(abs(fract(q.x*.7+h)-.5)<.14&&f>.24&&f<.44) c=mix(vec3(.12,.16,.17),vec3(.35,.22,.1),hash(vec2(b,3.)))*.6; } }
  vec3 L=vec3(size.x*.5,size.y*.12,D*.5)-q; float d2=dot(L,L); vec3 lamp=office?vec3(.72,.86,.90):mix(vec3(1.,.62,.28),vec3(1.,.78,.48),fract(h*5.1)); return c*lamp*(office?.95:2.0)/(1.+.55*d2);
}
vec3 gloss(vec3 N, vec3 V, vec3 L, float al, vec3 F0){ // highlight of one light, scaled so a white diffuse surface would return dot(N,L)
  vec3 H=normalize(L+V); float nh=max(dot(N,H),0.),nl=max(dot(N,L),0.),nv=max(dot(N,V),.04),vh=max(dot(V,H),0.),a2=al*al,d=nh*nh*(a2-1.)+1.;
  return (F0+(1.-F0)*pow(1.-vh,5.))*(a2/(d*d))*(.25/(mix(nl,1.,al*.5)*mix(nv,1.,al*.5)))*nl;
}
// Follows the view ray down into the relief of a surface. Returns the texture position that is really seen; z = how deep it lies, 0..1.
uniform sampler2DArray uHigh,uDet; uniform vec2 uLay[LAYERS];
vec3 sink(vec2 uv, float layer, float deep, vec3 vt, vec2 gx, vec2 gy, float n){ vec2 st=-vt.xy/max(vt.z,.12)*deep/n; float d=0.,h=1.-textureGrad(uHigh,vec3(uv,layer),gx,gy).r,pd=0.,ph=h; vec2 p=uv; for(float i=0.;i<n&&d<h;i+=1.){ pd=d; ph=h; p+=st; d+=1./n; h=1.-textureGrad(uHigh,vec3(p,layer),gx,gy).r; } float a=ph-pd,b=d-h,k=clamp(b/max(a+b,1e-4),0.,1.); return vec3(p-st*k,clamp(mix(d,pd,k),0.,1.)); }
#ifdef SKIN
// The drawings of a car, magnified without steps.
vec4 soft(vec3 uv, vec2 gx, vec2 gy){ const vec2 Z=vec2(1024.,256.); if(max(length(gx*Z),length(gy*Z))>1.1) return textureGrad(uSigns,uv,gx,gy); vec2 t=uv.xy*Z-.5,f=fract(t); t-=f; vec2 f2=f*f,f3=f2*f,w0=(1.-3.*f+3.*f2-f3)/6.,w1=(4.-6.*f2+3.*f3)/6.,w3=f3/6.,w2=1.-w0-w1-w3,a=w0+w1,b=w2+w3,p0=(t-.5+w1/a)/Z,p1=(t+1.5+w3/b)/Z; 
  return (textureLod(uSigns,vec3(p0,uv.z),0.)*a.x+textureLod(uSigns,vec3(p1.x,p0.y,uv.z),0.)*b.x)*a.y+(textureLod(uSigns,vec3(p0.x,p1.y,uv.z),0.)*a.x+textureLod(uSigns,vec3(p1,uv.z),0.)*b.x)*b.y; }
// What is inside a car: seats, dashboard, steering wheel. x: distance, y: 1 cloth, 2 plastic.
float rb(vec3 p, vec3 b, float r){ vec3 q=abs(p)-b+r; return length(max(q,0.))+min(max(q.x,max(q.y,q.z)),0.)-r; }
vec2 cabin(vec3 p){ float h=uCab.z-.92,sf=uCab.x+1.02; vec3 q=vec3(abs(p.x)-.36,p.y-h,p.z-sf); float s=rb(q-vec3(0.,.50,0.),vec3(.24,.085,.26),.07); vec3 b=q-vec3(0.,.86,.30); b.z-=b.y*.24-b.x*b.x*.9; s=min(s,rb(b,vec3(.225,.31,.065),.055)); s=min(s,rb(q-vec3(0.,1.245,.41),vec3(.125,.070,.045),.04)); s=min(s,length(vec2(abs(q.x)-.055,q.z-.40))-.007+step(.12,abs(q.y-1.16)));
  if(uCab.w<1.9&&uCab.y>1.){ float sr=min(uCab.y-.80,.86); vec3 r=vec3(p.x,p.y-h,p.z-sr); s=min(s,rb(r-vec3(0.,.52,0.),vec3(.64,.09,.24),.07)); vec3 c=r-vec3(0.,.84,.27); c.z-=c.y*.30; s=min(s,rb(c,vec3(.64,.27,.065),.06)); }
  float d=rb(p-vec3(0.,uCab.z-.125,uCab.x+.22),vec3(.74,.12,.27),.07); d=min(d,rb(p-vec3(-.36,uCab.z+.01,uCab.x+.36),vec3(.19,.045,.09),.04)); vec3 w=p-vec3(-.36,uCab.z-.02,sf-.46); w.yz=mat2(.91,-.41,.41,.91)*w.yz; float wh=min(length(vec2(length(w.xy)-.185,w.z))-.014,rb(w-vec3(0.,-.01,.012),vec3(.18,.020,.012),.010)); wh=min(wh,rb(w-vec3(0.,0.,.02),vec3(.055,.045,.02),.02)); d=min(d,wh); d=min(d,rb(p-vec3(0.,uCab.w-.17,uCab.x+.78),vec3(.11,.026,.012),.012));
  return s<d?vec2(s,1.):vec2(d,2.); }
vec3 inCar(vec3 bend, vec3 light, float seed){ mat3 M=mat3(uB[0]); vec3 rd=normalize(normalize(vRest-uCarEye)+bend),p=vRest; float back=uCab.w>1.9?uCab.x+1.75:uCab.y+.04; vec3 lo=vec3(-.80,.30,uCab.x-.06),hi=vec3(.80,uCab.w-.055,back); vec3 k=(mix(lo,hi,step(0.,rd))-p)/(rd+vec3(1e-5)); float far=max(min(k.x,min(k.y,k.z)),0.),t=.015; vec2 h=vec2(1.); bool hit=false;
  for(int i=0;i<26&&t<far;i++){ h=cabin(p+rd*t); if(h.x<.004){ hit=true; break; } t+=max(h.x,.006); }
  vec3 q=p+rd*min(t,far); float down=.22+.78*smoothstep(uCab.z-.50,uCab.z+.25,q.y); vec3 glow=light*.55; const vec3 CL[4]=vec3[4](vec3(.115,.105,.092),vec3(.075,.078,.085),vec3(.10,.045,.040),vec3(.13,.095,.06)); vec3 cl=CL[int(seed*3.99)];
  if(hit){ const vec2 e=vec2(.004,-.004); vec3 n=normalize(e.xyy*cabin(q+e.xyy).x+e.yyx*cabin(q+e.yyx).x+e.yxy*cabin(q+e.yxy).x+e.xxx*cabin(q+e.xxx).x); vec3 al=h.y<1.5?cl*(.75+.5*texture(uNoise,q.xy*5.+q.zz*3.).b)*(1.-.5*smoothstep(.42,.5,abs(fract(q.x*9.)-.5))):vec3(.030,.031,.033); vec3 g=vec3(0.); if(h.y>1.5&&uCoat.a>.5&&n.z>.3) g=vec3(.03,.10,.06)*smoothstep(.10,.09,abs(q.x+.36))*smoothstep(.016,.012,abs(q.y-uCab.z)); return al*(street(M*normalize(n+vec3(0.,.25,0.)))*3.2+vec3(.05,.045,.04)+glow*1.8*(.45+.55*max(n.y,0.)))*down+g; }
  bool side=far==k.x; bool open=q.y>uCab.z+.035&&q.y<uCab.w-.115; if(side) open=open&&abs(q.z-uCab.x-1.17)>.045&&q.z>uCab.x+.25+(q.y-uCab.z)*.9&&q.z<uCab.y-.32-(q.y-uCab.z)*.6; else if(far==k.z) open=open&&abs(q.x)<.66; else open=false; if(uCab.w>1.9&&far==k.z&&rd.z>0.) open=false;
  if(open) return street(M*rd)*.62; return cl*.6*(glow*1.4+vec3(.03,.028,.025)+street(M*vec3(-rd.x,.3,-rd.z))*1.4)*down; }
#endif
// How much light a surface takes from L. In skin it spreads: red light furthest, so bumps soften and the edge of a shadow turns warm.
vec3 lit(vec3 N, vec3 Ng, vec3 L, float skn){ float a=dot(N,L); if(skn<.5) return vec3(max(a,0.)); float b=dot(Ng,L); vec3 w=vec3(.34,.13,.07); vec3 d=max((mix(vec3(b),vec3(a),vec3(.20,.55,.75))+w)/(1.+w),0.); return d*d*(1.6-.6*d); }
void main(){
#ifdef SKIN
  vec4 PT=clamp(vPaint,0.,1.);  // at the rim of a tiny triangle the hardware can overshoot wildly
  float layer=vTM.x,skinAO=uCar>=0.?PT.a:mix(.34,1.,PT.a); int mat=0;
#else
  float layer=vTM.x; int mat=int(vTM.y+.5);
#endif
   vec3 Ng=normalize(vNrm), V=uEye-vPos; float dist=length(V); V/=dist; bool world=vLM.z>=0.;
  vec3 px=dFdx(vPos),py=dFdy(vPos); vec2 ux=dFdx(vUV),uy=dFdy(vUV); vec3 p2=cross(py,Ng),p1=cross(Ng,px); float sg=dot(cross(px,py),Ng)<0.?-1.:1.;
  vec3 T=(p2*ux.x+p1*uy.x)*sg,B=(p2*ux.y+p1*uy.y)*sg; float tl=inversesqrt(max(max(dot(T,T),dot(B,B)),1e-20)); T*=tl; B*=tl;
  vec2 UV=vUV; float sunk=0.,deep=0.;
  vec3 base,N=Ng; float a=.5,emis=0.,boost=1.25,rough=.5,metal=0.,skn=0.,hr=0.;
#ifdef SKIN
  vec3 lamp=vec3(0.); float pane=0.,seed=0.,coatK=0.;
  if(uCar>=0.){ // a car: its drawings say what each spot is made of
    vec3 r=vRest,an=abs(normalize(vRN)),dx=dFdx(r),dy=dFdy(r); float H=vTM.y,v=an.x>max(an.y*.62,an.z*1.05)?(r.x>0.?0.:1.):an.z>an.y*.48?2.:3.; vec2 q,gx,gy;
    if(v<1.5){ q=vec2(r.z/CAR_SPAN+.5,1.-r.y/H); gx=vec2(dx.z/CAR_SPAN,-dx.y/H); gy=vec2(dy.z/CAR_SPAN,-dy.y/H); }
    else if(v<2.5){ q=vec2((clamp(r.x/CAR_WIDE,-.49,.49)+.5)*.5+(r.z>0.?.5:0.),1.-r.y/H); gx=vec2(dx.x/CAR_WIDE*.5,-dx.y/H); gy=vec2(dy.x/CAR_WIDE*.5,-dy.y/H); }
    else { q=vec2(r.z/CAR_SPAN+.5,r.x/CAR_WIDE+.5); gx=vec2(dx.z/CAR_SPAN,dx.x/CAR_WIDE); gy=vec2(dy.z/CAR_SPAN,dy.x/CAR_WIDE); }
    vec4 m=soft(vec3(q,uCar+v),gx,gy); if(v>1.5&&((v<2.5&&abs(r.z)<uPlate.z-.46&&r.y<uCab.z-.05)||(r.y<uCab.z-.10&&length(vec2(abs(r.z)-uPlate.z+.84,r.y-.325))<.388))) m=vec4(0.);  // the drawing of nose and tail stops at the wheel arches
    float plate=min(m.r,m.g),amber=min(m.b,m.a),jet=min(m.r,m.b); m.rg-=plate; m.ba-=amber; m.rb-=jet; float any=clamp(m.r+m.g+m.b+m.a+plate+amber+jet,0.,1.); { float k=smoothstep(.22,.78,any)/max(any,.01); m*=k; plate*=k; amber*=k; jet*=k; any*=k; } seed=hash(uB[0][3].xz); mat3 M3=mat3(uB[0]);
    float d1=texture(uNoise,r.zy*.31).r,d2=texture(uNoise,r.zx*.23+.4).r,fl=texture(uNoise,(an.x>.5?r.zy:r.zx)*9.).b; vec3 lens=r.z<0.?vec3(.62,.63,.60):vec3(.26,.010,.008);
    base=uCoat.rgb*.52*m.r*(.90+.18*d2)+vec3(.006,.007,.008)*m.g+vec3(.52,.53,.55)*m.b+lens*m.a+vec3(.62,.63,.60)*plate+vec3(.52,.17,.02)*amber+vec3(.009,.010,.012)*jet+vec3(.016)*(1.-any);
    rough=.75-.50*m.r-.69*m.g-.48*m.b-.60*m.a-.3*plate-.55*amber-.55*jet; metal=smoothstep(.60,.95,m.b); N=normalize(Ng+(fl-.5)*.012*m.r); pane=m.g; coatK=m.r+jet; if(abs(r.x)>uPlate.w+.012){ metal=max(metal,m.g); base=mix(base,vec3(.75),m.g); pane=0.; }
    if(dist<12.){ float a1=dFdx(any),a2=dFdy(any),det=dot(px,p2); float mm=max(length(dx),length(dy)); N=normalize(abs(det)*N-sign(det)*(p2*a1+p1*a2)*.0018*(1.-smoothstep(.0012,.0042,mm))); } // shut lines are grooves
    if(plate>.2&&r.z*(r.z<0.?-1.:1.)>1.){ vec2 pq=vec2((r.z<0.?-r.x:r.x)/.150,((r.z<0.?uPlate.x:uPlate.y)-r.y)/.043)*.5+.5; vec2 gp=vec2(length(dx.xy),length(dy.xy)); float id=floor(seed*15.99); vec2 cell=vec2(mod(id,4.),floor(id/4.)); float f=clamp((gp.x+gp.y)*.5*850.,.01,8.); base=mix(base,textureLod(uSigns,vec3((cell+clamp(pq,.02,.98))/4.,PLATETEX),log2(f)).rgb*.8,plate); }
    float lens_=m.a+amber; if(lens_>.2&&dist<18.){ bool nose=r.z<0.; vec2 g=nose?vec2(r.x*85.,r.y*22.):r.xy*vec2(78.),cc=fract(g)-.5; vec3 rl=normalize(r-uCarEye); vec2 in_=(r.xy+rl.xy/max(abs(rl.z),.3)*.045); vec3 ln=normalize(vec3(cc.x*(nose?1.5:1.2),cc.y*(nose?.35:1.2),nose?-1.:1.)); N=normalize(mix(N,M3*ln,.62)); vec2 bw=fract(in_*vec2(nose?6.2:7.5,nose?7.6:9.))-.5; float bowl=exp(-dot(bw,bw)*9.);
      if(nose) base=mix(base,mix(vec3(.10,.105,.11),vec3(.55,.56,.55),bowl)*(.75+.5*cc.x),m.a); else base*=mix(1.,.45+1.5*bowl+.5*(cc.x+cc.y),lens_*.9); }
    float dirt=smoothstep(.62,.18,r.y+(d1-.5)*.42)*.75+smoothstep(.45,.85,d2)*.28*max(vRN.y,0.)+.10*d1; dirt*=1.-.75*m.a-.6*m.g; base=mix(base,vec3(.052,.044,.034),clamp(dirt,0.,1.)*.8); rough=mix(rough,.85,clamp(dirt,0.,1.)*.75);
    { vec2 gq=an.y>.5?r.zx:an.x>an.z?r.zy:r.xy; float side=1.-smoothstep(.35,.7,an.y),old=fract(seed*7.31),paint_=clamp(m.r+jet,0.,1.);
      vec2 dq=gq*.21+seed; float s0=texture(uNoise,dq).r; vec2 dg=vec2(texture(uNoise,dq+vec2(.012,0.)).r,texture(uNoise,dq+vec2(0.,.012)).r)-s0; vec3 ax=vec3(0.,0.,1.),ay=an.y>.5?vec3(1.,0.,0.):vec3(0.,1.,0.); if(an.y<=.5&&an.x<=an.z) ax=vec3(1.,0.,0.); N=normalize(N-M3*(ax*dg.x+ay*dg.y)*.20*paint_);  // panels are never quite flat
      vec4 sc=texture(uDet,vec3(gq*1.15+seed*3.,3.)); float gm=textureLod(uTiles,vec3(.5,.5,GRIMETEX),12.).g, gf=texture(uTiles,vec3(gq*.36+seed*5.,GRIMETEX)).g/max(gm,.01);
      float run=smoothstep(.50,.92,texture(uNoise,vec2(gq.x*.62+seed,r.y*.075)).g)*side; dirt=clamp(dirt+run*.42*smoothstep(1.35,.55,r.y)+(1.-side)*.16*d2+max(1.-gf,0.)*2.2*(.35+.65*old),0.,1.);
      base*=mix(1.,clamp(.10+.92*gf,.45,1.15),paint_*.8); base*=mix(1.,.80+.40*sc.b,paint_*(1.-smoothstep(3.,10.,dist))); rough=mix(rough,rough+.10+.26*(1.-min(gf,1.))+(sc.a-.5)*.30,paint_);
      base=mix(base,vec3(.052,.044,.034),clamp(dirt-.12,0.,1.)*.42*(1.-.8*m.g-.7*m.a));
      float ar=length(vec2(abs(r.z)-uPlate.z+.84,r.y-.325)),rn=texture(uNoise,gq*.9+seed).r; float ru=side*paint_*smoothstep(.25,.75,old)*max(smoothstep(.10,.0,ar-.375-rn*.12),smoothstep(.12,.0,r.y-.27-rn*.12)); base=mix(base,mix(vec3(.11,.036,.012),vec3(.045,.018,.010),rn),ru); rough=mix(rough,.92,ru); if(ru>.4) dirt=1.; }
    if(any>.5&&dirt<.6) mat=4; lamp=(r.z<0.?vec3(7.,6.2,4.6)*m.a+vec3(.70,.19,.015)*amber:vec3(2.2,.05,.03)*m.a)*uCoat.a; }
  else { vec3 w=pow(abs(normalize(vRN)),vec3(5.)); w/=w.x+w.y+w.z; vec3 rp=vRest*vTM.y,g=vec3(0.); vec4 t=vec4(0.); vec2 rm=vec2(0.);
    for(int i=0;i<3;i++){ vec2 uv=i==0?rp.zy:i==1?rp.xz:rp.xy; uv.y=-uv.y; uv+=float(i)*.37; vec2 gx=dFdx(uv),gy=dFdy(uv); float k=w[i]; if(k<.02) continue;
      vec3 a=(p2*gx.x+p1*gy.x)*sg,b=(p2*gx.y+p1*gy.y)*sg; float l=inversesqrt(max(max(dot(a,a),dot(b,b)),1e-20)); vec4 n=textureGrad(uNorm,vec3(uv,layer),gx,gy); vec2 xy=n.xy*2.-1.; t+=k*textureGrad(uTiles,vec3(uv,layer),gx,gy); g+=k*(a*l*xy.x+b*l*xy.y); rm+=k*n.zw; }
    vec3 mean=textureLod(uTiles,vec3(.5,.5,layer),12.).rgb; t.rgb=min(t.rgb/max(mean,vec3(.01)),vec3(1.65)); base=mix(vec3(dot(t.rgb,vec3(.3,.55,.15))),t.rgb,.4)*PT.rgb; 
#ifdef HUMANTEX
    skn=1.-step(.5,abs(layer-HUMANTEX)); hr=1.-step(.5,abs(layer-HAIRTEX));
#endif
    N=normalize(Ng+g*mix(.95,.50,skn));  // paint is the true colour, the tile only adds grain
     rough=rm.x; metal=rm.y; float dk=uLay[int(layer+.5)].y,nd=uGun==1?.45:1.-smoothstep(3.,8.,dist);
     if(nd>0.){ vec3 dn=vec3(0.); vec2 bl=vec2(0.); float K=dk>6.5&&dk<7.5?9.:5.; for(int i=0;i<3;i++){ float k=w[i]; if(k<.06) continue; vec2 uv=i==0?vRest.zy:i==1?vRest.xz:vRest.xy; uv.y=-uv.y; uv*=K; vec2 gx=dFdx(uv),gy=dFdy(uv); vec3 a=(p2*gx.x+p1*gy.x)*sg,b=(p2*gx.y+p1*gy.y)*sg; float l=inversesqrt(max(max(dot(a,a),dot(b,b)),1e-20)); vec4 d=textureGrad(uDet,vec3(uv,dk),gx,gy); vec2 xy=d.xy*2.-1.; dn+=k*(a*l*xy.x+b*l*xy.y); bl+=k*d.zw; } N=normalize(N+dn*1.1*nd); base*=mix(1.,.45+1.1*bl.x,nd); rough=clamp(rough+(bl.y-.5)*.4*nd,.08,1.); } if(layer>=GLOWTEX-.5&&layer<=GLOWTEX+.5){ base=PT.rgb; N=Ng; rough=.10; metal=0.; } }
#else
  if(layer>2010.5){ // burning gas at the muzzle, drawn on top as light
    vec2 q=vUV*2.-1.; float s=floor(uTime*60.)*1.37,n=fbm(q*2.6+s),m;
    if(layer>2011.5){ float z=1.-vUV.y,w=.50*sqrt(z)*(1.-z*.55)+.10; m=exp(-pow(abs(q.x)/max(w*(.35+1.1*n),.02),2.)*1.8)*smoothstep(0.,.07,z)*pow(max(1.-z,0.),1.1+1.6*n)*1.5; }
    else { float A=atan(q.y,q.x),r=length(q),k=.30+.55*noise(vec2(A*1.9+s,s))*noise(vec2(A*.8+s*2.,3.)); m=exp(-pow(r/k,1.7)*2.4)*smoothstep(1.,.55,r)*(.45+1.1*n); }
    base=mix(vec3(1.,.36,.10),vec3(1.,.82,.60),smoothstep(.12,.75,m)); oCol=vec4(base*(2.6*m*m+.35*m)*min(vCol.a,1.),0.); return; }
  else if(layer>1999.5){ base=screen(int(layer-1999.5),vUV,uTime); emis=1.; boost=1.05; rough=layer>2000.5&&layer<2001.5?1.:.15; }
  else if(layer>999.5){ vec4 t=layer>POSTER0-.5&&layer<POSTER0+5.5?texture(uPosters,vec3(vUV,layer-POSTER0)):texture(uSigns,vec3(vUV,layer-1000.)); base=t.rgb; a=t.a; boost=1.5; rough=.38; }
  else { vec2 lay=uLay[int(layer+.5)]; float reach=uLite==1?0.:mat==1?70.:15.;
    if(world&&lay.x>0.&&dist<reach){ deep=lay.x*(1.-smoothstep(reach*.55,reach,dist)); vec3 vt=vec3(dot(V,T),dot(V,B),max(dot(V,Ng),0.)); vec3 q=sink(vUV,layer,deep,vt,ux,uy,floor(mix(mat==1?26.:lay.x>.05?40.:18.,lay.x>.05?20.:7.,vt.z))); UV=q.xy; sunk=q.z; }
    vec4 t=textureGrad(uTiles,vec3(UV,layer),ux,uy), n=textureGrad(uNorm,vec3(UV,layer),ux,uy); base=t.rgb; a=t.a; vec2 xy=n.xy*2.-1.; N=normalize(T*xy.x+B*xy.y+Ng*sqrt(max(1.-dot(xy,xy),.05))); rough=n.z; metal=n.w;
    float near=uLite==1?0.:1.-smoothstep(3.,13.,dist); if(near>0.&&a<.6){ vec2 dv; vec3 da,db; if(world){ vec3 w=vPos+(T*(UV.x-vUV.x)+B*(UV.y-vUV.y))*4.; vec3 an=abs(Ng); if(an.y>.5){ dv=w.xz; da=vec3(1.,0.,0.); db=vec3(0.,0.,1.); } else if(an.x>an.z){ dv=vec2(w.z,-w.y); da=vec3(0.,0.,1.); db=vec3(0.,-1.,0.); } else { dv=vec2(w.x,-w.y); da=vec3(1.,0.,0.); db=vec3(0.,-1.,0.); } dv*=2.; } else { dv=vUV*3.; da=T; db=B; }
      near*=1.-1.8*fract(lay.y); vec4 d=texture(uDet,vec3(dv,floor(lay.y+.01))); vec2 k=d.xy*2.-1.; if(uGun==1) near*=.40; N=normalize(N+(da*k.x+db*k.y)*1.15*near); base*=mix(1.,.42+1.16*d.b,near); rough=clamp(rough+(d.a-.5)*.42*near,.04,1.); } }
#endif
  if(a<.25) discard;
  if(emis==0.) emis=clamp((a-.5)*2.-.02,0.,1.)*1.02;
  vec3 light,Ld; float open=1.;
#ifdef SKIN
  emis=0.;
#endif
  if(world){ light=texture(uLM,vLM).rgb; vec4 l=texture(uLD,vLM); Ld=l.xyz*2.-1.; open=l.w; light+=vec3(.0122,.0138,.0188)*(.44+.56*open); base*=vCol.rgb; if(uShN>0) light=max(light-shadeTake(vPos,Ng),light*.09); }
  else {
    light=clamp(vCol.rgb,0.,50.);
#ifdef SKIN
    light*=skinAO;
#endif
    vec3 o=vec3(vLM.xy,1.-abs(vLM.x)-abs(vLM.y)); if(o.z<0.) o.xy=(1.-abs(o.yx))*vec2(o.x>=0.?1.:-1.,o.y>=0.?1.:-1.); Ld=normalize(o)*.62; }
  if(deep>0.&&mat!=1){ // the relief shades itself: hollows get less light, and ridges throw shadows away from the lamp
    vec3 lt=vec3(dot(Ld,T),dot(Ld,B),dot(Ld,Ng)); float up=max(lt.z,.08)/max(length(lt),1e-3),sh=0.; vec2 st=lt.xy/max(length(lt),1e-3)/max(up,.22)*deep; for(int i=1;i<=6;i++){ float t=float(i)/6.*sunk; float h=1.-textureGrad(uHigh,vec3(UV+st*t,layer),ux,uy).r; sh=max(sh,(sunk-t-h)*(1.-float(i)/9.)); }
    light*=(1.-.80*clamp(sh*3.2,0.,1.)*clamp(length(Ld),0.,1.))*(1.-.42*sunk*sunk); }
  else if(deep>0.) light*=1.-.62*sunk;
  // Dirt: stains, streaks down walls, and grime where surfaces meet.
  bool wallish=abs(Ng.y)<.5; float wet=0.,pud=0.;
  if(world&&layer<999.5&&emis<.2){
    vec2 wp=wallish?(abs(Ng.x)>abs(Ng.z)?vPos.zy:vPos.xy):vPos.xz; float n1=texture(uNoise,wp*.061).r,n2=texture(uNoise,wp*.27+.31).r,st=wallish?texture(uNoise,vec2(wp.x*.21,wp.y*.055)).g:0.;
    float shut=1.-open, d=smoothstep(.66,1.25,n1*.45+n2*.35+shut*.95+st*.14); float outd=wallish&&openSky(vPos+Ng*.24)<=0.?.38:1.; base=mix(base,base*vec3(.46,.40,.33),d*.8*mix(.6,1.,(outd-.38)*1.6)); float pol=wallish?1.-smoothstep(.22,.42,rough):0.; rough=mix(rough,.92,d*.55*(1.-.85*pol)); if(pol>.0) rough=mix(rough,max(rough,.20),pol);
    base*=mix(1.,mix(1.22,.88,n1*.7+st*.3)*mix(1.,.86,smoothstep(.62,.95,st)),outd);
    if(!wallish) base*=1.-.35*smoothstep(.75,1.,texture(uNoise,wp*.11+.7).a)*smoothstep(.50,.72,n2)*(1.-smoothstep(5.,16.,dist))*step(layer,3.5);
  }
  float refl=0.; vec3 inside=vec3(0.);
  if(mat==1){ if(emis<=.4) base*=1.-2.4*emis; vec2 cell=floor(UV*vec2(2.,1.)); float h=hash(cell+floor(Ng.xz*3.+.5)*7.+layer*3.1);
    if(emis>.4){ bool office=layer==39.||layer==41.; vec2 pc=fract(UV*vec2(2.,1.))*vec2(2.,4.); float lit=office?step(.80,h):step(.76,h); vec3 rd=vec3(dot(-V,T),dot(-V,B),dot(V,Ng)); float far=smoothstep(60.,150.,dist);
      vec3 r=vec3(0.); if(lit>.5){ float k=fract(h*57.); vec3 c=room(pc,vec2(2.,4.),rd,k,office); c=mix(c,office?vec3(.15,.17,.17):vec3(.26,.155,.075),far); float x=pc.x*.5; if(!office){ float cw=.10+.28*fract(k*13.); float cur=step(abs(x-.5),.36)*step(.36-cw,abs(x-.5)); c=mix(c,vec3(.34,.15,.08)*(.6+.4*sin(x*150.)),cur*.85); } else if(pc.y<1.1+2.*fract(k*9.)) c=mix(c,vec3(.13,.135,.12)*(.45+.55*smoothstep(.2,.5,abs(fract(pc.y*14.)-.5)*2.)),.85*(1.-far)); r=c*(.10+.85*pow(fract(k*31.),1.6)); }
      inside=r; base=vec3(.010,.012,.016); emis=0.; refl=.05+.75*pow(1.-max(dot(Ng,V),0.),5.); rough=.06; N=normalize(mix(N,Ng,.8)+.006*sin(vec3(pc.yxy)*9.+h*40.)); } }
  if(mat==5){ float f=step(.12,hash(vec2(floor(uTime*13.),7.)))*(.75+.25*step(.3,hash(vec2(floor(uTime*21.),3.)))); emis*=f; }
  if(mat==1&&inside==vec3(0.)) emis=0.;
#ifndef SKIN
  if(mat==4){ rough=min(rough,.16); N=normalize(mix(N,Ng,.75)); }
#endif
  vec2 grain=N.xz-Ng.xz;
  if(mat==2&&Ng.y>.9){ // rain-soaked road
    float n1=texture(uNoise,vPos.xz*.031).r,n2=texture(uNoise,vPos.xz*.17).r; float w=n1*.72+n2*.28+(sunk-.45)*.05; float op=openSky(vPos+vec3(0.,.1,0.)); wet=smoothstep(.12,.42,w)*mix(.30,1.,op); pud=smoothstep(.53,.62,w)*mix(.45,1.,op);
    base*=mix(1.,.50,wet); 
#ifdef GRAVELTEX
    if(layer==GRAVELTEX){ pud*=smoothstep(.60,.70,w); wet*=.72; rough=mix(rough,mix(.60,.05,pud),wet); } else
#endif
    rough=mix(rough,mix(.36,.05,pud),wet); vec3 rip=vec3(texture(uNoise,vPos.xz*.9+uTime*.011).r-.5,0.,texture(uNoise,vPos.zx*.9-uTime*.013).r-.5)*.02; N=normalize(mix(N,Ng+rip,pud)); if(dist<22.&&op>0.){ vec2 rp=ripples(vPos.xz)*op*(1.-smoothstep(9.,22.,dist)); N=normalize(N+vec3(rp.x,0.,rp.y)*mix(.05,.30,pud)); }
  }
  bool water=mat==7; if(water){ // a shallow pool: tiles below, bent by the waves, with light dancing over them
    vec2 w=vPos.xz; vec3 rip=vec3(texture(uNoise,w*.55+uTime*.050).r-.5,0.,texture(uNoise,w.yx*.55-uTime*.061).r-.5)*.34; vec2 rp=ripples(w*1.7); N=normalize(Ng+rip+vec3(rp.x,0.,rp.y)*.42); vec2 fl=w+N.xz*.55-V.xz/max(V.y,.25)*.24,tc=abs(fract(fl*6.5)-.5);
    float ca=pow(clamp(1.-abs(texture(uNoise,fl*.42+uTime*.021).r-texture(uNoise,fl*.42-uTime*.018+.4).r)*5.,0.,1.),4.); base=mix(vec3(.020,.058,.064),vec3(.055,.085,.085),smoothstep(.41,.47,max(tc.x,tc.y)))*(.75+.5*hash(floor(fl*6.5)))*(.55+1.9*ca); rough=.05; metal=0.; mat=4; }
  if(mat==3) { rough*=.75; }
  float film=0.;
#ifdef SKIN
  if(uGun==0&&uWet>0.){ float op=openSky(vPos+Ng*.15),dry=rough; if(op>0.){ vec3 r=vRest,an=abs(vRN); rough=mix(rough,uCar>=0.?rough*.55:max(rough*.82,min(rough,.52)),op); if(uCar<0.) base*=mix(1.,.74,op); else { vec2 q=(an.y>.55?r.zx:an.x>an.z?r.zy:r.xy)*2.1; vec4 b=texture(uDet,vec3(q,2.)); float m=smoothstep(.40,.62,b.b)*op*(1.-smoothstep(3.5,10.,length(fwidth(q))*512.)); vec3 t1=normalize(cross(N,vec3(.31,.2,.93))),t2=cross(N,t1); N=normalize(N+(t1*(b.x-.5)+t2*(b.y-.5))*3.4*m); rough=mix(rough,.05,m*.8); base*=mix(1.,.72,m); if(uBurn.w<=0.&&dry<.62) mat=4; } } }
  vec3 nx=dFdx(N),ny=dFdy(N); float turn=min(dot(nx,nx)+dot(ny,ny),1.);  // how much the surface turns within a pixel: thin edges have no sharp mirror image
  if(uCar>=0.&&uBurn.w>0.){ // round the fire the paint is burnt to char and ash, flaking at the rim, with smoke stains beyond
    vec3 off=vPos-uBurn.xyz; float d=length(off*vec3(1.,.75,1.)); if(d<2.3){ vec3 w=pow(abs(normalize(vRN)),vec3(4.)); w/=w.x+w.y+w.z;
      #define TRI(s,o) dot(w,vec3(texture(uNoise,vRest.zy*(s)+o).r,texture(uNoise,vRest.xz*(s)+o).r,texture(uNoise,vRest.xy*(s)+o).r))
      float nb=TRI(.31,.0),nm=mix(.5,TRI(.83,.37),.6),ns=mix(.5,TRI(2.3,.71),.55),gr=texture(uNoise,(vRest.xz+vRest.yy)*7.).b;
      float e=d+(nb-.5)*.30+(nm-.5)*.34, K=smoothstep(1.42,.72,e+(ns-.5)*.36), stain=1.-smoothstep(.85,2.0,e-.20*max(vRN.y,0.));
      vec3 ch=mix(vec3(.012,.011,.010),vec3(.026,.024,.022),ns)*(.7+.6*gr); ch=mix(ch,vec3(.036,.021,.014),smoothstep(.45,.75,nm)*smoothstep(.55,1.05,e)*.8*coatK);
      base*=mix(vec3(1.),vec3(.22,.185,.155),stain*(.75+.25*nm)); base=mix(base,ch,K); rough=mix(rough,.86+.12*gr,max(K,stain*.6)); metal*=1.-K; pane*=1.-.92*max(K,stain*.5); 
      lamp+=vec3(1.5,.28,.03)*pow(max(1.-abs(ns-.5)*30.,0.),2.)*pow(max(1.-e/.55,0.),1.5)*(.7+.3*sin(uTime*4.+nb*30.)); } }
  if(uCar>=0.&&pane>.3){ float F=.05+.95*pow(1.-max(dot(N,V),0.),5.); lamp+=(dist<34.?inCar(transpose(mat3(uB[0]))*(Ng-N)*.55,light,seed):vec3(.012,.012,.013))*pane*(1.-F)*.72; }
#else
  if(world&&layer<999.5&&mat!=2&&mat!=1&&!water&&emis<.3){ float op=openSky(vPos+Ng*.24);
    if(op>0.){ if(Ng.y>.7){ float n1=texture(uNoise,vPos.xz*.047+.2).r,n2=texture(uNoise,vPos.xz*.23).r; film=op; pud=op*smoothstep(.55,.70,n1*.62+n2*.26+(sunk-.12)*.30); base*=mix(1.,.56,op); rough=mix(rough,mix(.38,.06,pud),op); N=normalize(mix(N,Ng,pud*.92)); if(dist<20.){ vec2 rp=ripples(vPos.xz+3.7)*op*(1.-smoothstep(8.,20.,dist)); N=normalize(N+vec3(rp.x,0.,rp.y)*mix(.04,.28,pud)); } }
      else if(wallish){ vec2 wp=abs(Ng.x)>abs(Ng.z)?vPos.zy:vPos.xy; float run=smoothstep(.60,.90,texture(uNoise,vec2(wp.x*.55,wp.y*.045+uTime*.085)).g)*smoothstep(.35,.7,texture(uNoise,vec2(wp.x*.13,.3)).r)*op; base*=mix(1.,.70,op*.85); rough=mix(mix(rough,rough*.62,op),.10,run*.8); } } }
#endif
  vec3 F0=mix(vec3(.04),base,metal), dif=base*(1.-metal*.62); float al=max(rough*rough,.0025);
  float dn=clamp(length(Ld),0.,1.); Ld/=max(dn,1e-3); 
#ifdef SKIN
  const float KL=.09;
#else
  const float KL=.24;
#endif
  float gd=dot(Ng,Ld),ge=max(gd,0.)+KL;  // the added part keeps light that only grazes a wall from blowing up its bumps
  vec3 flat_=light; light*=mix(1.,min((max(dot(N,Ld),0.)+KL)/ge,1.8),dn*mix(.92,.45,skn));
  float alb=min(al+.05,1.); if(uGun==1){ alb=max(alb,.24); ge=max(ge,.34); } float albs=world&&abs(Ng.y)<.5?max(alb,.26):alb; vec3 sp=flat_*dn/(world&&abs(Ng.y)<.5?max(ge,.62):ge)*min(gloss(N,V,Ld,albs,F0),vec3(9.))*smoothstep(-.05,.22,gd);  // baked light knows its direction only roughly, so walls get a broad sheen from it
  vec3 R=reflect(-V,N);
  vec3 dl=vec3(0.);
  for(int i=0;i<uNL;i++){ vec3 L=uLP[i].xyz-vPos; float d2=dot(L,L), r=uLP[i].w; float k=d2/(r*r); if(k>=1.) continue; k=1.-k*k; L*=inversesqrt(d2+1e-4); vec3 c=uLC[i]*(k*k/(d2+.6)); if(uGun==1) c=mix(c,vec3(dot(c,vec3(.33))),.25)*.20; else if(i==uHero&&dot(Ng,L)>-.1) c*=heroLit(vPos+Ng*.03-uLP[i].xyz);
#ifdef SKIN
    c*=mix(1.,skinAO,.6);
#endif
    dl+=c*lit(N,Ng,L,skn); if(world||uBlend==0||rough<.25) sp+=c*min(gloss(N,V,L,alb,F0),vec3(9.)); }
  if(uTorch==1&&uGun==0){ vec3 L=normalize(uTorchP-vPos),c=torchLight(vPos,Ng); if(c.r>0.){
#ifdef SKIN
    c*=mix(1.,skinAO,.7);
#endif
    dl+=c*lit(N,Ng,L,skn); if(world||uBlend==0||rough<.25) sp+=c*min(gloss(N,V,L,alb,F0),vec3(9.)); } }
  if(uGun==0&&vPos.x>58.1&&vPos.x<79.9&&vPos.z>11.1&&vPos.z<36.9&&vPos.y>-.2&&vPos.y<6.05&&!(vPos.z<14.4&&vPos.x>65.3&&vPos.x<71.7)&&layer<1999.5){ // spots from the mirror ball in the club (City::club), turning slowly
    vec3 bd=vPos-vec3(69.,5.,25.); float bl=length(bd); bd/=max(bl,.01); float th=asin(clamp(bd.y,-1.,1.))*6.4,row=floor(th),cn=max(4.,floor(23.*cos((row+.5)/6.4))); vec2 q=vec2(fract(atan(bd.z,bd.x)/6.28319+uTime*.018)*cn,th),id=vec2(mod(floor(q.x),cn),row),f=fract(q)-.5; float h=hash(id+4.); f-=(vec2(hash(id+9.),hash(id+17.))-.5)*.45;
    float sz=.11+.05*hash(id+23.),sq=max(abs(f.x),abs(f.y))*.6+length(f)*.5; vec3 sc=h<.62?vec3(1.,.90,.78):h<.76?vec3(1.,.22,.50):h<.88?vec3(.30,.48,1.):vec3(1.,.62,.22); if(bl>.6) dl+=sc*step(.38,h)*smoothstep(sz+.035,sz-.02,sq)*(max(dot(N,-bd),0.)*.9+.1*max(dot(Ng,-bd),0.))*(world?9.:3.8)/(1.+bl*bl*.012); }
#ifdef HAIRTEX
  if(hr>.5){ // hair shines in a band across the strands, not in a spot; they run down the head
    sp*=.30; vec3 up=normalize(uB[0][1].xyz+vec3(0.,1e-4,0.)),T=normalize(up-Ng*dot(up,Ng)+vec3(1e-4)); T=normalize(T+N*(.10+.30*(dot(base,vec3(.33))/(dot(PT.rgb,vec3(.33))+.01)-1.))); vec3 H=normalize(Ld+V); float th=dot(T,H),b=sqrt(max(1.-th*th,0.)); sp+=flat_*dn*(vec3(.035)*pow(b,90.)+PT.rgb*.30*pow(b,18.))*smoothstep(-.1,.4,dot(Ng,Ld));
    for(int i=0;i<uNL;i++){ vec3 L=uLP[i].xyz-vPos; float d2=dot(L,L),r=uLP[i].w,k=d2/(r*r); if(k>=1.) continue; k=1.-k*k; L*=inversesqrt(d2+1e-4); th=dot(T,normalize(L+V)); b=sqrt(max(1.-th*th,0.)); sp+=uLC[i]*(k*k/(d2+.6))*(vec3(.030)*pow(b,90.)+PT.rgb*.25*pow(b,18.))*smoothstep(-.1,.4,dot(Ng,L))*skinAO; } }
#endif
  if(layer>999.5) sp*=.35;
  vec3 et=vec3(1.); float eg=1.; if(!world){ et=vCol.rgb/max(max(vCol.r,max(vCol.g,vCol.b)),.001); if(uBlend==0&&vCol.a>0.) eg=min(vCol.a,1.); }
  float fres=pow(1.-max(dot(N,V),0.),5.), occ=clamp(dot(flat_,vec3(1.1)),0.,1.);
  vec3 c=dif*(light+dl)+base*et*(emis*boost*eg)+base*(world?vCol.a:0.)+sp+inside;
  c+=metal*F0*(flat_*(.40+1.1*pow(max(dot(R,Ld),0.),mix(6.,1.5,rough)))+dl*.4);
  if(uGun==1) c+=flat_*(F0*metal*(2.4*smoothstep(.05,.8,R.y)+.5)*(1.-.6*rough)+.10*fres);
#ifdef SKIN
  c+=lamp; if(mat==4) { refl=(.055+.85*fres)*(1.-rough*.9)+metal*.45; if(uCar>=0.&&uWet>0.) refl=mix(refl,max(refl,.075+.90*fres),openSky(vPos+Ng*.15)); c+=mix(street(R),streetSoft(R),smoothstep(.04,.45,turn))*1.3*refl*(1.-.6*smoothstep(.1,.8,turn))*skinAO; refl=0.; }
#else
  if(mat==4) refl=.05+.75*fres;
#endif
#ifndef SKIN
  if(uBlend==1&&!world&&rough<.25&&layer<999.5&&layer!=GLASSTEX&&vLM.z>=-1.5) c+=mix(flat_*.55,street(R)*1.4,openSky(vPos+Ng*.2))*(.05+.95*fres);  // a wet stain
#endif
  if(refl>0.) c+=((mat==1||water?street(R)*(water?1.6:1.):sky(R)*1.5)+flat_*.10)*refl;
  if((mat==2||mat==3||film>0.)&&Ng.y>.9){
    float amt=mat==2?mix(.05,1.,max(pud,wet*.34)):mat==3&&film==0.?.75*(1.-rough):max(pud,film*.30); float f=.035+.965*pow(1.-max(dot(Ng,V),0.),5.);
    if(uReflOn==1&&abs(vPos.y-uReflY)<.21){ bool damp=mat==2||film>0.; float far=damp?mix(.45,.96,smoothstep(1.5,8.,dist)):0.; vec2 off=(N.xz-Ng.xz-grain*(1.-pud)*far)*(damp?.16:.05)/(1.+dist*.06); float sm=damp?mix(.024,.0025,pud):.006*rough+.001,lod=max(log2(sm*float(textureSize(uRefl,0).y))-.4,0.); vec2 uv=gl_FragCoord.xy/uRes+off; vec3 rc=vec3(0.);  // grain too fine to see smears the image upright, as on real wet asphalt
      for(int i=-3;i<=3;i++) rc+=textureLod(uRefl,uv+vec2(0.,float(i)*sm),lod).rgb*(4.-abs(float(i))); c+=rc/16.*amt*f*1.35; }
    else if(mat==2||film>0.) c+=street(R)*amt*f;
  }
  if(!world&&uBlend==0&&emis<.2){ float op=uGun==1?openSky(uEye):openSky(vPos+Ng*.15),ao_=1.;
#ifdef SKIN
    ao_=skinAO; if(uCar>=0.) op=0.; else { float nv=max(dot(N,V),0.),rim=pow(1.-nv,2.6)*(.45+.55*smoothstep(-.5,.7,N.y)); c+=((base*.8+.010)*(.12+.88*nv*nv)*mix(vec3(.030,.031,.034),vec3(.088,.086,.092),op)+(base*.9+.030)*rim*mix(vec3(.05,.047,.045),vec3(.62,.42,.20),op))*ao_; }
#endif
    if(op>0.) c+=(mix(street(R),streetSoft(R),smoothstep(.12,.42,rough)*(1.-.62*metal))*(F0*(.6+1.4*metal)+.55*fres)*(1.-rough*.85)+dif*(streetSoft(normalize(N+vec3(0.,.3,0.)))*1.1+vec3(.012,.015,.021)))*op*ao_; }
  if(uGun==0){ float fog=1.-exp(-max(dist-10.,0.)*.0062); fog*=smoothstep(-2.,0.,max(vPos.y,uEye.y)); c=mix(c,horizon(-V)*.75,fog*(emis>.5?.45:1.)); }
  c=clamp(c,0.,90.); if(!(c.r+c.g+c.b>=0.)) c=vec3(0.); if(uLite==1) c*=min(1.,4./max(c.r,max(c.g,max(c.b,.001))));
#ifndef SKIN
  if(uBlend==1&&layer==GLASSTEX){ // window glass: the street mirrored in it, stronger at a slant, with a film of dust and old wiping
    float nv=abs(dot(N,V)),F=.055+.945*pow(1.-nv,5.); vec3 Rg=reflect(-V,normalize(N+(vec3(texture(uNoise,vPos.xy*.21+vPos.z*.21).r,texture(uNoise,vPos.zy*.17).r,0.)-.5)*.018)); float op=max(openSky(vPos+Ng*.4),openSky(vPos-Ng*.4)); if(op>0.){ vec2 gp=vec2(vPos.x+vPos.z,-vPos.y); vec4 b=texture(uDet,vec3(gp*2.6,2.)); float m=smoothstep(.45,.62,b.b),tr=smoothstep(.62,.86,texture(uNoise,vec2(gp.x*1.9,gp.y*.10-uTime*.055)).g)*smoothstep(.4,.6,texture(uNoise,vec2(gp.x*.4,.7)).r); float nearby=1.-smoothstep(3.,11.,dist); vec2 k=((b.xy-.5)*m*2.2+vec2((texture(uNoise,vec2(gp.x*1.9+.01,gp.y*.10-uTime*.055)).g-.5)*tr*.14,0.))*nearby; vec3 si=normalize(vec3(Ng.z,0.,-Ng.x)); Rg=reflect(-V,normalize(N+(si*k.x-vec3(0.,1.,0.)*k.y)*op)); F=clamp(F+(.10*m+.02*tr)*op*nearby,0.,1.); }
    float within=openSky(vPos+(dot(Ng,V)>0.?Ng:-Ng)*.4)>0.?0.:1.;
    float film=smoothstep(.40,.90,texture(uNoise,vec2(vPos.x+vPos.z,vPos.y)*.31).r*.55+texture(uNoise,vec2(vPos.x-vPos.z,vPos.y)*.09+.3).r*.5); float al=clamp(F+.035+.10*film,0.,1.); vec3 g=mix(street(Rg)*1.25,vec3(.060,.060,.056)*(.55+.9*smoothstep(-.2,.5,Rg.y)),within)*F+vCol.rgb*vec3(.55,.56,.54)*(.03+.10*film)+sp*.25; oCol=vec4(g/al,al); return; }
#endif
  if(uBlend==1){ oCol=vec4(c,vCol.a); if(vLM.z<-1.5) oCol=vec4(base*vCol.rgb,vCol.a); return; }
  oCol=vec4(c,uGun==1?0.:1.);
}
)";
static const char* SKY_VS = "out vec2 vP; void main(){ vec2 p=vec2((gl_VertexID<<1)&2,gl_VertexID&2)*2.-1.; vP=p; gl_Position=vec4(p,.99999,1.); }";
static const char* SKY_FS = R"(
in vec2 vP; out vec4 oCol; uniform vec3 uRight,uUp,uFwd;
void main(){ vec3 d=normalize(uFwd+uRight*vP.x+uUp*vP.y); vec3 c=sky(d); float s=dot(d,uSun);
  vec2 sq=vec2(atan(d.z,d.x)*110.,d.y*120.),sp=floor(sq); float st=step(.9975,hash(sp))*smoothstep(.14,.03,length(fract(sq)-.5)); vec3 stars=st*smoothstep(.12,.6,d.y)*(.6+.4*sin(uTime*2.+hash(sp+1.)*40.))*vec3(.8,.85,1.)*.10;
  float R=.0105; vec3 mu=normalize(cross(vec3(0.,1.,0.),uSun)),mv=cross(uSun,mu); vec2 m=vec2(dot(d,mu),dot(d,mv))/R; float ml=length(m); vec3 moon=vec3(0.); if(s>0.&&ml<1.15){ float sea=smoothstep(.38,.62,fbm(m*1.7+4.)),cr=fbm(m*6.+9.); moon=vec3(.85,.82,.72)*mix(1.,.55,sea)*(.75+.4*cr)*sqrt(max(1.-ml*ml*.75,0.))*smoothstep(1.02,.97,ml); }
  float cl=0.; vec3 cc=vec3(0.); if(d.y>-.02){ vec2 p=d.xz/(max(d.y,0.)+.16); float n=fbm(p*vec2(.50,1.1)+vec2(uTime*.006,0.)); cl=smoothstep(.22,.60,n); float n2=fbm(p*1.7+7.-uTime*.004); vec3 under=mix(vec3(.019,.023,.031),vec3(.066,.046,.036),azim(d)); cc=under*(.55+1.0*n2)+vec3(.30,.34,.42)*pow(max(s,0.),30.)*(1.-cl*.6)*.26; cl=max(cl,.62*smoothstep(.35,.60,n)); cl*=smoothstep(-.02,.1,d.y)*.94; }
  c=mix(c+stars+moon,cc+moon*.10*(1.-cl*.8)+vec3(.050,.055,.062)*pow(max(s,0.),500.),cl);
  float az=atan(d.z,d.x)*26.; for(int i=0;i<2;i++){ float f=float(i); float b=floor(az*(1.+f)+f*13.); float h=(.05+.10*hash(vec2(b,f))*hash(vec2(floor(b/5.),f+3.))+.02)*(1.-f*.35); if(d.y<h&&d.y>-.05){ vec3 bc=horizon(d)*mix(.55,.22,f); vec2 wq=vec2(az*(1.+f)*9.,d.y*230.),wf=fract(wq); float w=step(.93,hash(floor(wq)+f))*step(.25,wf.x)*step(wf.x,.75)*step(.3,wf.y)*step(wf.y,.75); c=bc+w*mix(vec3(.55,.33,.14),vec3(.34,.42,.45),step(.6,hash(floor(wq)+9.)))*.55; } }
  oCol=vec4(c,1.); }
)";
static const char* SPRITE_VS = R"(
layout(location=0) in vec3 aPos; layout(location=1) in vec2 aUV; layout(location=2) in vec4 aCol; layout(location=3) in float aKind; layout(location=4) in vec3 aMore; uniform mat4 uVP; out vec2 vUV; out vec4 vCol; flat out float vK; flat out vec3 vS;
void main(){ vUV=aUV; vCol=aCol; vK=aKind; vS=aMore; gl_Position=uVP*vec4(aPos,1.); })";
static const char* SPRITE_FS = R"(
in vec2 vUV; in vec4 vCol; flat in float vK; flat in vec3 vS; out vec4 oCol; uniform sampler2D uDep; uniform vec2 uNF,uRes; uniform float uSoft,uLight;
float lin(float z){ z=z*2.-1.; return 2.*uNF.x*uNF.y/(uNF.y+uNF.x-z*(uNF.y-uNF.x)); }
void put(vec3 c, float a, vec3 glow){ a=clamp(a,0.,1.); vec3 o=c*a+glow; if(a<.003&&max(o.r,max(o.g,o.b))<.003) discard; oCol=vec4(o,uLight>0.?0.:a); }
void main(){
  float r=length(vUV),a=0.,age=vS.x,sd=vS.y*37.,x=vUV.x,y=vUV.y; vec3 c=vCol.rgb; vec2 q=vUV,u=vec2(sin(vS.z),cos(vS.z)); float near=lin(gl_FragCoord.z),gap=uSoft>0.?lin(texelFetch(uDep,ivec2(gl_FragCoord.xy),0).r)-near:9.; int k=int(vK+.5);
  if(k==0) put(c,vCol.a*pow(max(1.-r,0.),2.)*smoothstep(0.,.7,gap),vec3(0.));
  else if(k==1){ // smoke: torn at the rim, lit from above, thinning into holes as it grows old
    float n=fbm(q*1.5+sd-u*age*.7),n2=fbm(q*3.9-sd+n*1.7-u*age*1.1),up=fbm((q+u*.17)*1.5+sd-u*age*.7); float d=1.02-r*r*1.05+1.25*(n-.5)+.75*(n2-.5)-.16-.48*age; a=smoothstep(0.,.72,d)*smoothstep(1.,.72,r)*vCol.a;
    float lit=clamp(.80+2.1*(n-up)+.30*dot(u,q)+.7*(n2-.5),.30,1.7); a*=smoothstep(0.,.35,gap)*smoothstep(.12,.75,near); c=c/(1.+.9*max(c.r,max(c.g,c.b))); put(c*lit,a,vec3(0.)); }
  else if(k==7){ // burning gas that boils, cools from the outside in and is left as soot
    float z=sqrt(max(1.-r*r,0.)); vec2 s=q/(.50+.62*z); float n=fbm(s*1.35+sd-u*age*.8),n2=fbm(s*3.3-sd+n*1.9-u*age*1.5),n3=fbm(s*7.5+sd+n2*1.5); float d=1.05-r*r*1.1+1.15*(n-.5)+.65*(n2-.5)+.35*(n3-.5)-.08-.75*age*age; a=smoothstep(0.,.30,d)*smoothstep(1.,.84,r)*vCol.a;
    float h=clamp(1.9*(n2-.5)+1.3*(n-.5)+.8*(n3-.5)+.62+.22*z-1.55*age,0.,1.); vec3 e=mix(vec3(.30,.020,.001),vec3(2.0,.46,.045),smoothstep(.12,.55,h)); e=mix(e,vec3(3.3,1.55,.46),smoothstep(.55,1.,h)); e*=smoothstep(.04,.26,h);
    float lit=clamp(.7+1.3*(n2-.5)+.35*dot(u,q),.25,1.5); a*=smoothstep(0.,.45,gap)*smoothstep(.12,.9,near); put(c*lit*(1.-smoothstep(.1,.5,h)),a,e*a); }
  else if(k==2||k==11){ // a spark or a tracer: hot in the middle, cooling as it flies
    if(k==2&&abs(vS.z)<90.&&uLight<.5) { put(c,vCol.a*smoothstep(1.,.6,r),vec3(0.)); return; }
    float i=exp(-x*x*(k==2?9.:5.))*(k==2?smoothstep(-1.,.55,y)*smoothstep(1.,.8,y):smoothstep(-1.,.3,y)*smoothstep(1.,.9,y)); i=max(i-.007,0.); if(k==2) c*=mix(vec3(1.),vec3(1.,.42,.16),smoothstep(.15,.9,age)); put(c,vCol.a*i*1.5,vec3(0.)); }
  else if(k==3) put(c,vCol.a*smoothstep(.2,.0,abs(r-.8)),vec3(0.));
  else if(k==4){ // a tongue of fire: gas that rises, thins and tears
    sd=vCol.r*37.; y=vUV.y*.5+.5; float t=uTime*(1.+.25*fract(sd)); q=vec2(vUV.x*1.1,y); float n=fbm(vec2(q.x*1.7+sd,q.y*2.1-t*1.7)),n2=fbm(vec2(q.x*4.3-sd,q.y*4.4-t*3.1)),n3=fbm(vec2(q.x*9.+sd,q.y*8.-t*5.2)); q.x+=(n-.5)*1.15*y+(n2-.5)*.34*y;
    float w=.46*pow(max(1.-y,0.),.75)*smoothstep(-.06,.16,y)+.02,m=1.-abs(q.x)/w,d=m+(n2-.52)*2.1*y+(n3-.5)*1.1*y-.95*y*y; float hot=clamp(d,0.,1.); a=smoothstep(.0,.38,d)*smoothstep(.0,.06,y);
    c=mix(vec3(.75,.062,.004),vec3(1.65,.34,.028),smoothstep(.08,.66,hot)); c=mix(c,vec3(2.3,.86,.14),smoothstep(.62,1.,hot)*(1.-.75*y)); a*=vCol.a*smoothstep(0.,.18,gap); put(c*vCol.g,a,vec3(0.)); }
  else if(k==5){ // a drop stretched by its own flight, wet
    float w=y>.40?sqrt(max(1.-pow((y-.40)/.60,2.),0.)):pow(max((y+1.)/1.40,0.),1.4); float e=abs(x)/max(w,.001); a=smoothstep(1.,.62,e)*vCol.a; float shine=smoothstep(.55,0.,length(vec2((x+.28*w)*1.6,(y-.42)*1.3))); put(c*(1.15-.55*e*e),a,vec3(dot(c,vec3(.33)))*shine*5.*a); }
  else if(k==6){ // liquid torn open by a hit: a core that breaks into strings
    vec2 wv=q+.55*(vec2(fbm(q*2.6+sd),fbm(q*2.6-sd))-.5); float wr=length(wv); vec2 dv=wv/max(wr,.001); float f=fbm(dv*1.5+sd+wr*1.1-age*.5),f2=fbm(dv*3.6+sd*1.7+wr*3.2-age),h=fbm(q*(4.5+3.*age)+sd*2.3); float d=.95*(1.-r)+1.9*(f-.5)+.95*(f2-.5)-.30-.62*age; d=max(d,(noise(q*13.+sd)-.80-.12*age)*1.3*smoothstep(1.,.55,r)); a=smoothstep(0.,.075,d)*smoothstep(.16+.42*age,.30+.42*age,h+.35*(1.-r)*(1.-age)); float thick=clamp(d*1.6+(h-.5),0.,1.);
    float shine=smoothstep(.62,.80,fbm(q*11.+sd)); put(c*mix(1.35,.70,thick),a*vCol.a*smoothstep(1.,.88,r)*mix(.45,1.,thick),vec3(dot(c,vec3(.33)))*shine*1.6*a*vCol.a); }
  else if(k==8){ // a splinter of glass that flashes when it turns the right way
    float ph=vS.z*(5.+5.*fract(sd*3.1))+sd*2.; vec2 ax=vec2(cos(sd*5.),sin(sd*5.)),g=q+ax*dot(q,ax)*(1./max(abs(cos(ph)),.16)-1.); float w=-1.; for(int i=0;i<4;i++){ float t=float(i)*1.571+1.1*sin(sd*(1.3+float(i))); w=max(w,dot(g,vec2(cos(t),sin(t)))-(.22+.50*fract(sd*(1.7+float(i)*1.3)))); } a=smoothstep(.04,0.,w); float rim=smoothstep(-.075,-.015,w); c=c/(1.+1.6*max(c.r,max(c.g,c.b)));
    float gl=exp(-pow((dot(g,vec2(-ax.y,ax.x))+1.5*sin(ph*1.7+sd))*3.6,2.))*pow(abs(sin(ph)),3.); put(c*(.10+.62*rim),a*vCol.a*(.05+.34*rim),c*(gl*.85+.10*rim)*a*vCol.a); }
  else if(k==9){ // a broken-off chip
    float w=-1.; for(int i=0;i<5;i++){ float t=float(i)*1.257+.8*sin(sd*(1.+float(i))); w=max(w,dot(q,vec2(cos(t),sin(t)))-(.42+.36*fract(sd*(1.3+float(i))))); } a=smoothstep(.08,0.,w); put(c*(.55+.75*fbm(q*1.6+sd)+.35*dot(u,q)),a*vCol.a,vec3(0.)); }
  else if(k==10){ // an energy bolt: white hot along the middle, coloured haze round it, fading out behind
    float t=smoothstep(-1.,.72,y)*smoothstep(1.,.80,y),w=mix(.25,1.,smoothstep(-1.,.6,y)); float core=exp(-x*x*55./(w*w)),halo=max(exp(-x*x*6./(w*w))-.003,0.),fl=.80+.40*noise(vec2(y*5.-uTime*30.,sd)); put(c*halo*.70*fl+(c*.6+vec3(dot(c,vec3(.30))))*core*1.7,vCol.a*t,vec3(0.)); }
  else if(k==13){ // grit and powder blown out of a bullet hole: streaks that race outwards and leave the middle empty
    vec2 bq=q+.30*(vec2(fbm(q*2.3+sd),fbm(q*2.3-sd*1.7))-.5); float br=length(bq); vec2 dv=bq/max(br,.001); float f=fbm(dv*1.35+sd),f2=fbm(dv*3.6-sd+br*1.1),f3=fbm(q*6.5+sd*2.-dv*age*1.6); float reach=.06+1.9*smoothstep(.30,.75,f)+.70*(f2-.5); float e=r/max(reach,.05);
    a=smoothstep(1.,.05,e)*(.10+1.25*smoothstep(.36,.68,.55*f2+.45*f3))*smoothstep(1.15*age-.50,1.15*age+.15,r);
    vec2 gc=floor(q*34.),gf=fract(q*34.)-.5; float g=step(.90+.07*age,hash(gc+floor(sd*9.)))*smoothstep(.40,.18,length(gf))*smoothstep(1.25,.90,e)*smoothstep(.05,.30,r); a=max(a*.75,g*.75)*smoothstep(1.,.86,r)*vCol.a*smoothstep(0.,.05,gap)*smoothstep(.10,.55,near); c=c/(1.+.9*max(c.r,max(c.g,c.b))); put(c*(.70+.55*f3+.25*dot(u,q)),a,vec3(0.)); }
  else if(k==14){ // a veil of dust: folded sheets, no puffs, drawn out one way and gone before it takes a shape
    vec2 ax=vec2(cos(sd*3.),sin(sd*3.)); vec2 s=q+ax*dot(q,ax)*(-.45+.25*fract(sd)); vec2 wp=vec2(fbm(s*1.6+sd-u*age*.5),fbm(s*1.6-sd*1.3+u*age*.4))-.5; vec2 t=s*1.25+wp*2.2; float n=fbm(t*1.3+sd),n2=fbm(t*3.1-sd),rg=1.-abs(2.*fbm(t*2.2+sd*2.)-1.); float body=smoothstep(.34+.12*age,.78,n)*(.45+.9*rg*rg)*(.65+.7*n2); float fall=pow(max(1.-dot(s,s)*1.12,0.),1.5);
    a=body*fall*smoothstep(1.,.80,r)*vCol.a*smoothstep(0.,.30,gap)*smoothstep(.15,.95,near); c=c/(1.+.9*max(c.r,max(c.g,c.b))); put(c*(.82+.55*(n2-.5)),a,vec3(0.)); }
  else { // a ball of charge with threads of light crawling over it
    float t=uTime*2.4+sd,n=fbm(q*2.3+vec2(t,-t*.7)),n2=fbm(q*3.9-vec2(t*.8,t)+n); float th=pow(max(1.-abs(n2-.5)*5.5,0.),5.)*smoothstep(1.,.35,r),core=exp(-r*r*16.); put(c*(.55*pow(max(1.-r,0.),2.5)+1.1*th)+(c*.5+vec3(dot(c,vec3(.25))))*core*1.5,vCol.a,vec3(0.)); }
}
)";
#define RAIN_LIB "uniform mat4 uVP; uniform vec3 uEye; uniform float uTime,uPix; uniform sampler2D uRain; uniform int uNG; uniform vec4 uGP[24]; uniform vec3 uGC[24],uTC,uTD,uHC; uniform vec4 uTP,uHP; out vec2 vUV; out vec4 vCol;\n" \
"float h1(float n){ return fract(sin(n*12.9898)*43758.5453); } float ground(vec2 p){ vec2 uv=(p-vec2(10.,0.))/160.+.5; return 80.-92.*texture(uRain,uv).r; }\n" \
"vec3 lamps(vec3 p, vec3 v){ vec3 c=vec3(.010,.011,.014); for(int i=0;i<uNG;i++){ vec3 L=uGP[i].xyz-p; float d2=dot(L,L),r=uGP[i].w; float k=max(1.-d2/(r*r*1.4),0.); float f=.35+2.2*pow(max(dot(v,L)*inversesqrt(d2+.01),0.),6.); c+=uGC[i]*k*k*f/(d2+1.5); } if(uTP.w>0.){ vec3 L=p-uTP.xyz; float d2=dot(L,L); c+=vec3(1.,.95,.86)*smoothstep(.86,.96,dot(L*inversesqrt(d2+1e-4),uTD))*7./(d2+3.); } if(uHP.w>0.){ vec3 L=uHP.xyz-p; float d2=dot(L,L); c+=uHC*max(1.-d2/(uHP.w*uHP.w),0.)*.35/(d2+1.2); } return c; }\n"
static const char* RAIN_VS = RAIN_LIB R"(
void main(){ int id=gl_VertexID/6,k=gl_VertexID%6; float n=float(id),R=13.,H=13.; vec3 h=vec3(h1(n),h1(n+.37),h1(n+.71)); float sp=mix(8.,11.,h1(n+.13)); vec2 wind=vec2(.10+.05*sin(uTime*.31),.045*sin(uTime*.23));
  vec3 p; p.y=fract(h.z-uTime*sp/H-(uEye.y-4.5)/H)*H+uEye.y-4.5; p.xz=(fract(h.xy-uEye.xz/(2.*R))*2.-1.)*R+uEye.xz; vec3 dir=normalize(vec3(wind.x,-1.,wind.y)); p.xz+=(p.y-uEye.y)*-wind; float len=.11+.11*h1(n+.55);
  vec3 q=p-dir*len,V=p-uEye; float d=length(V); if(p.y<ground(p.xz)+.02||d<.7){ gl_Position=vec4(2.,2.,2.,1.); vUV=vec2(0.); vCol=vec4(0.); return; }
  vec3 s=normalize(cross(dir,V)); float w=.0009+.0009*h1(n+.9),mn=d*uPix*.75,f=min(w/mn,1.); w=max(w,mn); float soft=.0016*max(4.-d,0.); f*=w/(w+soft); w+=soft; vec2 c=vec2(k==1||k==2||k==4?1.:-1.,k==2||k==4||k==5?1.:0.); vec3 P=mix(p,q,c.y)+s*c.x*w; vUV=vec2(c.x,c.y); vCol=vec4(lamps(p,V/d),(.62*f)*smoothstep(R,R*.6,d)*smoothstep(.8,4.5,d)); gl_Position=uVP*vec4(P,1.); }
)";
static const char* RAIN_FS = "in vec2 vUV; in vec4 vCol; out vec4 oCol; void main(){ float a=vCol.a*(1.-vUV.x*vUV.x)*smoothstep(0.,.15,vUV.y)*smoothstep(1.,.4,vUV.y); vec3 c=vCol.rgb*1.5; oCol=vec4(c/(1.+.6*max(c.r,max(c.g,c.b))),a); }";
static const char* SPLASH_VS = RAIN_LIB R"(
void main(){ int id=gl_VertexID/6,k=gl_VertexID%6; float n=float(id/5),b=float(id%5),R=8.,T=uTime*(2.6+1.4*h1(n+.2))+h1(n)*7.,e=fract(T),g=floor(T); vec2 h=vec2(h1(n+g*.173),h1(n*1.7+g*.311)); vec3 p; p.xz=(fract(h-uEye.xz/(2.*R))*2.-1.)*R+uEye.xz; p.y=ground(p.xz); float d=length(p-uEye);
  float s1=h1(n*3.1+b*7.7+g),an=6.2832*(b/5.+s1*.17),life=.35+.5*s1,q=e/life; if(p.y>uEye.y+.6||p.y<uEye.y-7.||d<.7||q>1.){ gl_Position=vec4(2.,2.,2.,1.); vUV=vec2(0.); vCol=vec4(0.); return; }
  float up=.035+.075*s1*s1,out_=.02+.05*h1(n+b*3.3); vec3 dir=vec3(cos(an),0.,sin(an)),o=p+dir*out_*q+vec3(0.,up*4.*q*(1.-q)+.003,0.),v=normalize(dir*out_+vec3(0.,up*4.*(1.-2.*q),0.)); vec3 V=(o-uEye)/d,s=normalize(cross(v,V)); float mn=d*uPix*.7,w=.0009+.0010*s1,f=min(w/mn,1.); w=max(w,mn); float len=max(w+.0045*(.3+abs(1.-2.*q))*(.4+s1),mn);
  vec2 c=vec2(k==1||k==2||k==4?1.:-1.,k==2||k==4||k==5?1.:-1.); vUV=c; vCol=vec4(lamps(o,V),.8*f*smoothstep(R,R*.5,d)); gl_Position=uVP*vec4(o+s*c.x*w+v*c.y*len,1.); }
)";
static const char* SPLASH_FS = "in vec2 vUV; in vec4 vCol; out vec4 oCol; void main(){ float r=dot(vUV,vUV); oCol=vec4(vCol.rgb*1.35,vCol.a*max(1.-r,0.)); }";
static const char* POST_VS = "out vec2 vUV; void main(){ vec2 p=vec2((gl_VertexID<<1)&2,gl_VertexID&2); vUV=p; gl_Position=vec4(p*2.-1.,0.,1.); }";
static const char* DOWN_FS = R"(
in vec2 vUV; out vec4 oCol; uniform sampler2D uSrc; uniform vec2 uPx; uniform int uFirst;
vec3 s(vec2 o){ vec3 c=texture(uSrc,vUV+o*uPx).rgb; if(uFirst==1){ c=min(c,vec3(12.)); float l=max(c.r,max(c.g,c.b)); c*=smoothstep(.75,1.6,l); } return c; }
void main(){ vec3 c=s(vec2(0.))*4.+s(vec2(-1.,-1.))+s(vec2(1.,-1.))+s(vec2(-1.,1.))+s(vec2(1.,1.)); oCol=vec4(c/8.,1.); })";
static const char* UP_FS = R"(
in vec2 vUV; out vec4 oCol; uniform sampler2D uSrc; uniform vec2 uPx;
void main(){ vec3 c=vec3(0.); for(int y=-1;y<=1;y++) for(int x=-1;x<=1;x++) c+=texture(uSrc,vUV+vec2(x,y)*uPx).rgb*float((2-abs(x))*(2-abs(y))); oCol=vec4(c/16.*.85,1.); })";
// Half-size pass: contact shadow in a, light scattered by the night air in rgb.
static const char* AIR_FS = R"(
in vec2 vUV; out vec4 oCol; uniform sampler2D uDep; uniform vec2 uTan,uNF,uPx; uniform vec3 uRight,uUp,uFwd,uEye; uniform int uNG; uniform vec4 uGP[32]; uniform vec3 uGC[32],uTD; uniform vec4 uTP; uniform float uAir;
float lin(vec2 uv){ float z=texture(uDep,uv).r*2.-1.; return 2.*uNF.x*uNF.y/(uNF.y+uNF.x-z*(uNF.y-uNF.x)); }
vec3 at(vec2 uv){ vec2 s=vec2(textureSize(uDep,0)); uv=(floor(uv*s+.01)+.5)/s; float z=lin(uv); return vec3((uv*2.-1.)*uTan*z,-z); }
void main(){ vec3 P=at(vUV); float z=-P.z, ao=1.;
  if(z<120.){ vec3 r=at(vUV+vec2(uPx.x,0.))-P,l=P-at(vUV-vec2(uPx.x,0.)),u=at(vUV+vec2(0.,uPx.y))-P,d=P-at(vUV-vec2(0.,uPx.y)); vec3 N=normalize(cross(abs(r.z)<abs(l.z)?r:l,abs(u.z)<abs(d.z)?u:d));
    float ign=fract(52.9829189*fract(dot(gl_FragCoord.xy,vec2(.06711056,.00583715)))),R=.75,occ=0.; vec2 sr=min(vec2(R/z)/uTan*.5,vec2(.16));
    for(int i=0;i<16;i++){ float a=(float(i)+ign)*2.39996,t=(float(i)+.5+ign*.5)/16.5; vec3 v=at(vUV+vec2(cos(a),sin(a))*sr*t)-P; float dd=dot(v,v); occ+=max(dot(v,N)-.010-.0022*z,0.)/(dd+.020)*max(1.-dd/(R*R),0.); }
    ao=mix(.24,1.,pow(clamp(1.-occ*.155,0.,1.),1.25)); ao=mix(ao,1.,smoothstep(50.,120.,z)); }
  vec3 rd=normalize(uFwd+uRight*(vUV.x*2.-1.)+uUp*(vUV.y*2.-1.)),s=vec3(0.); float T=min(length(P),160.);
  for(int i=0;i<uNG;i++){ vec3 q=uEye-uGP[i].xyz; float b=dot(rd,q),h=inversesqrt(max(dot(q,q)-b*b,0.)+.035); s+=uGC[i]*h*(atan((T+b)*h)-atan(b*h)); }
  if(uTP.w>0.){ float g=fract(52.9829189*fract(dot(gl_FragCoord.xy,vec2(.06711056,.00583715)))),e=min(T,16.),b=0.; for(int i=0;i<12;i++){ float t=.4+(e-.4)*(float(i)+g)/12.; vec3 L=uEye+rd*t-uTP.xyz; float d2=dot(L,L); b+=smoothstep(.87,.965,dot(L*inversesqrt(d2),uTD))/(d2+.8); } s+=vec3(1.,.95,.86)*b*(e/12.)*34.; }
  oCol=vec4(s*uAir,ao); }
)";
static const char* RESOLVE_FS = R"(
out vec4 oCol; uniform sampler2DMS uMs; uniform float uExposure;
void main(){ ivec2 p=ivec2(gl_FragCoord.xy); vec4 s=vec4(0.); float w=0.; for(int i=0;i<4;i++){ vec4 c=texelFetch(uMs,p,i); float k=1./(1.+max(c.r,max(c.g,c.b))*uExposure); s+=c*k; w+=k; } oCol=s/w; }
)";
static const char* BLUR_FS = R"(
in vec2 vUV; out vec4 oCol; uniform sampler2D uSrc,uDep; uniform vec2 uDir,uNF;
float lin(vec2 uv){ float z=texture(uDep,uv).r*2.-1.; return 2.*uNF.x*uNF.y/(uNF.y+uNF.x-z*(uNF.y-uNF.x)); }
void main(){ vec2 e=.25/vec2(textureSize(uDep,0)); float z=lin(vUV+e),w=0.; vec4 c=vec4(0.); for(int i=-3;i<=3;i++){ vec2 uv=vUV+uDir*float(i); float k=exp(-float(i*i)*.14)*max(1e-4,1.-abs(lin(uv+e)-z)/(.06*z+.05)); c+=texture(uSrc,uv)*k; w+=k; } oCol=c/w; }
)";
static const char* FINAL_FS = R"(
in vec2 vUV; out vec4 oCol; uniform sampler2D uHdr,uBloom,uAirTex; uniform vec4 uFlash; uniform float uDesat,uTime,uExposure,uGamma; uniform int uRetro; uniform vec2 uSrcRes; uniform float uSharp;
vec3 aces(vec3 x){ return clamp((x*(2.51*x+.03))/(x*(2.43*x+.59)+.14),0.,1.); }
float h2(vec2 p){ vec3 q=fract(vec3(p.xyx)*.1031); q+=dot(q,q.yzx+33.33); return fract((q.x+q.y)*q.z); }
void main(){ vec2 uv=vUV; if(uRetro==1) uv=(floor(uv*uSrcRes)+.5)/uSrcRes;
  vec4 h=texture(uHdr,uv),air=texture(uAirTex,uv); float m=clamp(h.a,0.,1.); vec3 c=h.rgb; if(uSharp>0.&&uRetro==0){ vec2 e=1./uSrcRes; vec3 n1=texture(uHdr,uv+vec2(e.x,0.)).rgb,n2=texture(uHdr,uv-vec2(e.x,0.)).rgb,n3=texture(uHdr,uv+vec2(0.,e.y)).rgb,n4=texture(uHdr,uv-vec2(0.,e.y)).rgb; c=clamp(c+(c-(n1+n2+n3+n4)*.25)*uSharp,min(c,min(min(n1,n2),min(n3,n4))),max(c,max(max(n1,n2),max(n3,n4)))); } float l0=max(c.r,max(c.g,c.b)); c*=mix(1.,mix(air.a,1.,smoothstep(.5,1.8,l0)),m); c+=air.rgb*mix(.12,1.,m);
  c+=texture(uBloom,uv).rgb*.34; vec2 q=vUV-.5; float v=dot(q,q); c*=1.-.95*v*(.55+v);
  c=aces(c*uExposure); c=pow(c,vec3(1./2.2)); float l=dot(c,vec3(.3,.55,.15)); c=mix(c,vec3(l),.10); c=mix(c,c*c*(3.-2.*c),.20); c+=vec3(-.007,.002,.017)*(1.-smoothstep(0.,.45,l))*smoothstep(0.,.06,l); c*=mix(vec3(1.),vec3(1.03,1.,.95),smoothstep(.4,1.,l));
  c+=(h2(floor(uv*uSrcRes)+fract(uTime*7.13)*517.)-.5)*mix(.034,.014,l);
  c=pow(max(c,0.),vec3(uGamma)); c=mix(c,vec3(dot(c,vec3(.3,.55,.15))),uDesat); { float fv=smoothstep(.22,.92,length((vUV-.5)*vec2(1.5,1.25))); c=mix(c,c*mix(vec3(1.),uFlash.rgb,.65)+uFlash.rgb*.42,clamp(uFlash.a*mix(.16,1.7,fv),0.,.92)); }
  if(uRetro==1){ c=pow(max(c,0.),vec3(.88)); int bx=int(mod(uv.x*uSrcRes.x,4.)),by=int(mod(uv.y*uSrcRes.y,4.)); int m4[16]=int[16](0,8,2,10,12,4,14,6,3,11,1,9,15,7,13,5); float d=(float(m4[by*4+bx])+.5)/16.-.5; vec3 n=vec3(9.,9.,7.); c=clamp(floor(c*n+d+.5)/n,0.,1.); }
  oCol=vec4(c,1.); })";
static const char* UI_VS = "layout(location=0) in vec4 aP; layout(location=1) in vec4 aC; uniform vec2 uRes; out vec2 vUV; out vec4 vC; void main(){ vUV=aP.zw; vC=aC; gl_Position=vec4(aP.x/uRes.x*2.-1.,1.-aP.y/uRes.y*2.,0.,1.); }";
static const char* UI_FS = "in vec2 vUV; in vec4 vC; out vec4 oCol; uniform sampler2D uFont; void main(){ float t=texture(uFont,vUV).r,w=clamp(fwidth(t)*.75,.004,.35),a=vUV.x<0.?1.:smoothstep(.5-w,.5+w,t); oCol=vec4(vC.rgb,vC.a*a); }";

