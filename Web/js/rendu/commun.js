// Ce que toutes les matières partagent : couleurs, lumière, ombres, brume. L'île est dessinée dans le repère du jeu : mètres, x et y au sol, z en haut.
import { Vector2, Vector3, Vector4, Matrix3, Matrix4 } from '../../vendor/three.module.min.js';

const lin = h => [0, 2, 4].map(i => { const v = parseInt(h.slice(i, i + 2), 16) / 255; return v <= 0.04045 ? v / 12.92 : ((v + 0.055) / 1.055) ** 2.4; });
const vec = c => `vec3(${c.map(x => x.toFixed(4)).join(',')})`;
/** Les couleurs de Massif, en lumière linéaire, comme dans Scripts/creer_materiaux.py. */
export const COULEURS = Object.fromEntries(Object.entries({
  CREME: 'F4E9D5', BITUME: '55463C', LATERITE: 'A9532E', SABLE: 'F3CF98', BASALTE: '3B2F2A', LAVEFROIDE: '241B19', HERBE: '5F7F1C', HERBECLAIRE: '8A9A2E', OLIVE: 'B79A2C',
  MOUTARDE: 'E3A72F', TERRA: 'D98A6A', ORANGE: 'C8450F', BOIS: '4A2A1C', EAUCLAIRE: 'A5EBDB', LAGON: '56D6C6', TURQUOISE: '22B5AC', PETROLE: '1A7480', PROFOND: '0E4B66', PETALE: 'D9331A', FORET: '3F6A1E',
}).map(([k, v]) => [k, lin(v)]));

export const CASCADES = 3;
/** Les réglages communs : un seul objet par valeur, partagé par toutes les matières. */
export const U = {
  T: { value: 0 }, brume: { value: 1 },
  ombre0: { value: null }, ombre1: { value: null }, ombre2: { value: null }, relief: { value: null }, reflets: { value: null },
  ombreM: { value: Array.from({ length: CASCADES }, () => new Matrix4()) },
  ombreT: { value: Array.from({ length: CASCADES }, () => new Vector4()) }, // taille d'un point de la carte, décalage le long de la normale
  sh: { value: Array.from({ length: 9 }, () => new Vector3()) },
  rayons: { value: new Matrix3() }, taille: { value: new Vector2(1, 1) },
};

export const SOLEIL = new Vector3(-0.80, -0.42, 0.50).normalize();

export const TETE = `precision highp float; precision highp int; precision highp sampler2D; precision highp sampler2DShadow; precision highp samplerCube;
#define sat(x) clamp(x,0.,1.)
const vec3 SOLEIL=vec3(${SOLEIL.toArray().map(x => x.toFixed(7)).join(',')});
uniform float T; uniform vec3 cameraPosition;
${Object.entries(COULEURS).map(([k, c]) => `const vec3 ${k}=${vec(c)};`).join('\n')}
vec3 linearise(vec3 c){return c*(c*(c*0.305306011+0.682171111)+0.012522878);}
`;

/** Pour les sommets : la normale rangée dans p.w, le vent, le passage à l'écran. */
export const SOMMETS = TETE + `uniform mat4 viewMatrix, projectionMatrix;
vec3 octa(float w){float a=floor((w+.5)/256.), b=w-a*256.; if(b>127.5){b-=256.; a+=1.;} vec2 e=vec2(a,b)/127.; vec3 n=vec3(e,1.-abs(e.x)-abs(e.y)); if(n.z<0.) n.xy=(1.-abs(n.yx))*vec2(n.x<0.?-1.:1.,n.y<0.?-1.:1.); return normalize(n);}
vec3 vent(vec3 P,float a){vec2 q=P.xy*100.; float r=sin(T*3.7+q.x*.013+q.y*.011+P.z)*.35, w=sin(T*1.1+q.x*.0012+q.y*.0017);
return vec3(w*.7+.45+r,cos(T*.83+q.x*.0015)*.5+r*.6,r*.5-abs(w)*.15)*a*.01;}
vec3 tourne(vec4 q,vec3 v){vec3 t=2.*cross(q.xyz,v); return v+q.w*t+cross(q.xyz,t);}
vec4 ecran(vec3 P){return projectionMatrix*(viewMatrix*vec4(P,1.));}
`;

/** Pour les points de l'image : lumière du soleil et du ciel, ombres, brume. */
export const LUMIERE = TETE + `
uniform sampler2DShadow ombre0, ombre1, ombre2; uniform sampler2D relief; uniform samplerCube reflets; uniform mat4 ombreM[${CASCADES}]; uniform vec4 ombreT[${CASCADES}]; uniform vec3 sh[9]; uniform float brume;
// Le sable et la terre au soleil renvoient une lumière chaude dans les ombres, surtout par en dessous.
#define REB(n) (vec3(.36,.17,.07)*(.70-.35*(n).z))
const vec3 RAYONS=vec3(1.,.7305,.4452)*5.6/3.14159265, VOILE=vec3(1.,.5457,.7157)*1.10;

float pcf(sampler2DShadow o,float px,vec3 q){
 // Neuf lectures filtrées, placées pour couvrir cinq points sur cinq
 vec2 uv=q.xy/px, b=floor(uv+.5), s=uv+.5-b, u0=4.-3.*s, u1=vec2(7.), u2=1.+3.*s, x0=(3.-2.*s)/u0-2., x1=(3.+s)/u1, x2=s/u2+2.;
 b=(b-.5)*px; float z=q.z, f=0.;
#define LIT(x,y) texture(o,vec3(b+vec2(x,y)*px,z))
 f+=u0.x*u0.y*LIT(x0.x,x0.y)+u1.x*u0.y*LIT(x1.x,x0.y)+u2.x*u0.y*LIT(x2.x,x0.y);
 f+=u0.x*u1.y*LIT(x0.x,x1.y)+u1.x*u1.y*LIT(x1.x,x1.y)+u2.x*u1.y*LIT(x2.x,x1.y);
 f+=u0.x*u2.y*LIT(x0.x,x2.y)+u1.x*u2.y*LIT(x1.x,x2.y)+u2.x*u2.y*LIT(x2.x,x2.y);
 return f/144.;}
float ombrage(vec3 P,vec3 N){
 float loin=texture(relief,P.xy/2910.+.5).r;
 if(loin<.01) return 0.;
 // De la carte la plus fine à la plus large : la première qui contient le point répond.
 vec3 q=(ombreM[0]*vec4(P+N*ombreT[0].y,1.)).xyz, e=abs(q-.5); if(max(max(e.x,e.y),e.z)<.49) return pcf(ombre0,ombreT[0].x,q)*loin;
 q=(ombreM[1]*vec4(P+N*ombreT[1].y,1.)).xyz; e=abs(q-.5); if(max(max(e.x,e.y),e.z)<.49) return pcf(ombre1,ombreT[1].x,q)*loin;
 q=(ombreM[2]*vec4(P+N*ombreT[2].y,1.)).xyz; e=abs(q-.5); float b=max(max(e.x,e.y),e.z); if(b<.49) return mix(pcf(ombre2,ombreT[2].x,q),1.,smoothstep(.40,.49,b))*loin;
 return loin;}

vec3 ciel9(vec3 n){return max(vec3(0.),sh[0]+sh[1]*n.y+sh[2]*n.z+sh[3]*n.x+sh[4]*(n.x*n.y)+sh[5]*(n.y*n.z)+sh[6]*(3.*n.z*n.z-1.)+sh[7]*(n.x*n.z)+sh[8]*(n.x*n.x-n.y*n.y));}
vec2 dfg(float r,float nv){vec4 k=r*vec4(-1.,-.0275,-.572,.022)+vec4(1.,.0425,1.04,-.04); float a=min(k.x*k.x,exp2(-9.28*nv))*k.x+k.y; return vec2(-1.04,1.04)*a+k.zw;}

/** genre : 0 matière ordinaire, 1 feuillage (la lumière passe au travers), 2 peau. sss : ce qui passe au travers.
    occ : les creux dessinés dans la matière. Comme dans la version Unreal, ils retiennent le rebond du sol (REB), pas la lumière du ciel : une trace de pas à l'ombre est grise, pas noire.
    Trois dixièmes restent, à la place de l'ombre de contact qu'Unreal calcule à l'écran ; les gens s'en font un peu plus à eux-mêmes. */
vec3 eclaire(vec3 base,vec3 N,vec3 V,vec3 P,vec3 Ng,float rug,float spe,float occ,vec3 sss,int genre){
 float nl=dot(N,SOLEIL), nv=max(dot(N,V),1e-3), s=(nl>0.||genre>0)?ombrage(P,Ng*(dot(Ng,SOLEIL)<0.?-1.:1.)):0.;
 vec3 r=vec3(0.);
 float f0=.08*spe, f90=min(1.,f0*50.);
 if(nl>0.&&s>0.){
  vec3 H=normalize(V+SOLEIL); float nh=max(dot(N,H),0.), vh=max(dot(V,H),0.), a=max(rug*rug,.03), a2=a*a, d=nh*nh*(a2-1.)+1., D=a2/(d*d), vis=.5/(nl*(nv*(1.-a)+a)+nv*(nl*(1.-a)+a)), F=f0+(f90-f0)*pow(1.-vh,5.);
  r+=(base+D*vis*F)*nl*s;
 }
 if(genre==1&&s>0.){ float w=sat((-nl+.5)/2.25), vl=max(-dot(V,SOLEIL),0.), d=vl*vl*(.1296-1.)+1.; r+=sss*w*(.1296/(d*d))*s; }
 else if(genre==2&&s>0.) r+=sss*mix(.225+.4584*pow(sat((nl+.5)/1.5),1.5),3.1416,sat(1.4*pow(max(-dot(V,SOLEIL),0.),12.)))*s;
 r*=RAYONS;
 vec3 a=base*ciel9(N); if(genre==1) a+=sss*ciel9(-N); else if(genre==2) a+=sss*ciel9(N);
 vec2 e=dfg(rug,nv); vec3 R=reflect(-V,N); float vu=mix(1.,occ,.3)*(genre==2?.85:1.);
 r+=(a+textureLod(reflets,R,rug*rug*5.+rug*1.).rgb*(f0*e.x+f90*e.y))*vu*VOILE;
 return r;}

vec3 embrume(vec3 c,vec3 P){
 vec3 d=P-cameraPosition; float L=length(d); if(L<90.||brume<.5) return c; d/=L; L-=90.;
 float dz=d.z*L*.0012, k=2.1e-4*exp2(-.0012*max(cameraPosition.z+d.z*90.,0.))*(abs(dz)>1e-3?(1.-exp2(-dz))/dz:1.);
 float o=min(1.-exp2(-k*L),.5), od=(1.-exp2(-k*max(L-200.,0.)));
 return c*(1.-o)+vec3(.52,.72,.66)*o+vec3(.75,.38,.12)*pow(max(dot(d,SOLEIL),0.),7.)*od;}
/** L'image garde de la place pour les très fortes lumières ; js/rendu/image.js fait l'inverse à la fin. */
vec4 rend(vec3 c,float a){c=max(c,vec3(0.)); return vec4(c/(1.+max(c.r,max(c.g,c.b))),a);}
`;

// Une matière fine posée sur un objet : 1 bois, 2 toile, 3 écorce, 4 crépi, 5 tôle, 6 paille, 7 pierre. Posée sur trois axes. W en cm.
export const GRAIN = `
void grain(vec3 W,vec3 N,float k,inout vec3 c,inout float Rg,out vec3 G,out float O){
 vec3 An=abs(N), Dx=dFdx(W), Dy=dFdy(W); O=1.; float cl=1.;
 bool haut=An.z>max(An.x,An.y), cote=An.x>An.y;
 vec2 q=haut?W.xy:(cote?W.yz:W.xz), qx=haut?Dx.xy:(cote?Dx.yz:Dx.xz), qy=haut?Dy.xy:(cote?Dy.yz:Dy.xz), e=vec2(0.);
 if(k>.5){
  q*=.01; qx*=.01; qy*=.01; vec4 t=vec4(.5,.5,.75,.5); bool couche=k>10.5, stipe=k>11.5; if(couche){k=stipe?3.:1.; q=q.yx; qx=qx.yx; qy=qy.yx;} vec2 ec=vec2(1.); float pe=1., f=1.;
  if(k<1.5){ec=vec2(1.6,.8); t=textureGrad(Boi,q*ec,qx*ec,qy*ec); pe=1.1;}
  else if(k<2.5){ec=vec2(5.); t=textureGrad(Toi,q*ec,qx*ec,qy*ec); pe=.45; f=.7;}
  else if(k<3.5){ec=stipe?vec2(.72,.42):vec2(1.1,.75); t=textureGrad(Eco,q*ec,qx*ec,qy*ec); pe=1.7; f=1.1;}
  else if(k<4.5){ec=vec2(.55); t=textureGrad(Ter,q*ec,qx*ec,qy*ec); vec2 z=vec2(.31,.07); vec4 s=textureGrad(Bru,q*z,qx*z,qy*z); pe=.30; f=.35; cl=.82+.36*s.r-.22*smoothstep(.62,.8,s.g);}
  else if(k<5.5){ec=vec2(.4); t=textureGrad(Bru,q*ec,qx*ec,qy*ec); float r=smoothstep(.62,.80,t.g*.6+t.b*.4); c=mix(c,vec3(.16,.055,.02),r*.6); Rg=mix(Rg,.9,r); t=vec4(.5,.5,.75,.35+.3*t.r); f=.6;}
  else if(k<6.5){ec=vec2(4.2,.55); t=textureGrad(Boi,q*ec,qx*ec,qy*ec); pe=2.6; f=1.7;}
  else{ec=vec2(.30); t=textureGrad(Roc,q*ec,qx*ec,qy*ec); pe=1.7;}
  e=(t.rg*2.-1.)*pe; if(couche) e=e.yx; O=mix(1.,sat(t.b*1.3),.8); cl*=max(.05,mix(1.,t.a*2.,f));
 } else cl=.93+.14*textureGrad(Bru,q*.006,qx*.006,qy*.006).r;
 c*=cl; G=haut?vec3(e,0.):(cote?vec3(0.,e):vec3(e.x,0.,e.y)); G-=N*dot(G,N);}
`;
