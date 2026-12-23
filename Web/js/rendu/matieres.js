// Les matières de Massif, portées de Scripts/creer_materiaux.py. P : place dans le monde, en mètres ; z : distance devant la caméra, en mètres.
import { RawShaderMaterial, GLSL3, DoubleSide, FrontSide, BackSide } from '../../vendor/three.module.min.js';
import { U, SOMMETS, LUMIERE, GRAIN, TETE } from './commun.js';
import { LOT } from './lot.js';

// Le ciel sans ses nuages, tel que le voit une direction ; h : hauteur, a : angle avec le soleil. Sert à la voûte et à ce que la mer en reflète.
const VOUTE = `vec3 voute(float h,float a){
 vec3 c=mix(vec3(.58,.77,.75),vec3(.085,.42,.54),pow(smoothstep(-.01,.27,h),.60));
 c=mix(c,vec3(.014,.155,.300),pow(smoothstep(.10,.95,h),.75));
 c=mix(c,vec3(.98,.72,.50),exp(-h*17.)*(.26+.50*exp(-a*1.1)));
 return c+vec3(1.,.60,.28)*(exp(-a*6.)*.46+exp(-a*1.8)*.12);}
`;
/** Les images dont une matière a besoin : { nom dans le code : image }. */
const images = L => Object.keys(L).map(k => `uniform sampler2D ${k};`).join(' ') + '\n';

export class Matieres {
  /** I : les images chargées, par leur nom (js/rendu/image.js). */
  constructor(I) { this.I = I; }
  fait(nom, sommets, points, L = {}, plus = {}) {
    const { uniforms = {}, ...reste } = plus, u = { ...U, ...uniforms };
    for (const k in L) u[k] = { value: this.I[L[k]] };
    const m = new RawShaderMaterial({ glslVersion: GLSL3, vertexShader: sommets, fragmentShader: images(L) + points, uniforms: u, ...reste });
    m.name = nom;
    return m;
  }

  // ---------------------------------------------------------------- Sol et route
  sol() {
    return this.fait('sol', SOMMETS + `
in vec3 position, normal; in vec4 couleur; in vec2 uv, bord; out vec3 vP, vN; out vec4 vV, vK; 
void main(){vP=position; vN=normal; vV=couleur; vK=vec4(uv,bord); gl_Position=ecran(position);}`,
    LUMIERE + `
in vec3 vP, vN; in vec4 vV, vK; layout(location=0) out vec4 sortie;
#define LIS(t,k,o) textureGrad(t,p*(k)+(o),dx*(k),dy*(k))
void main(){
 vec3 P=vP, N=normalize(vN), Cv=normalize(cameraPosition-P), Dx=dFdx(P), Dy=dFdy(P); vec4 V=vV; vec2 UV=vK.xy, K=vK.zw;
 vec2 p=P.xy, dx=Dx.xy, dy=Dy.xy; float h=P.z, a=abs(UV.x), z=distance(P,cameraPosition), lu=max(fwidth(UV.x),.004);
 vec4 b1=LIS(Bru,.0040,0.), b2=LIS(Bru,.047,.31), m=LIS(Ter,.052,.17);
 float n1=b1.r, n2=b1.b, n3=b2.g, n4=b2.b, pres=1.-smoothstep(30.,150.,z);
 float hh=h+(n1-.5)*46.+(n2-.5)*16.+(b2.r-.5)*6., sl=1.-N.z, plage=sat(V.r*1.6-.3);
 float lave=smoothstep(.35,.6,V.g+(n2-.5)*.6+(n3-.5)*.2), ocre=smoothstep(.35,.75,V.a+(n2-.5)*.5+(n3-.5)*.3);
 float Rug=.86, Spe=.07, O=1.; vec3 Emi=vec3(0.), c, G;
 // Sous la route, rien d'autre ne se voit : on ne calcule le terrain que là où il dépasse.
 float roule=a<2.6?1.:0.;
 if(roule<.5){
  // Herbe, et les étages colorés de la maquette
  vec4 t=LIS(Her,.417,0.);
  c=mix(HERBE,HERBECLAIRE,smoothstep(.38,.64,n1*.45+b1.g*.3+b2.r*.25));
  c=mix(c,HERBE*.72,smoothstep(26.,38.,hh)); c=mix(c,OLIVE,smoothstep(88.,108.,hh)); c=mix(c,MOUTARDE,smoothstep(122.,142.,hh));
  c=mix(c,TERRA,smoothstep(158.,180.,hh)); c=mix(c,ORANGE,smoothstep(202.,224.,hh)); c=mix(c,BOIS,smoothstep(250.,276.,hh));
  float haut=smoothstep(150.,200.,hh);
  c*=mix(t.a*2.,1.,.12)*(.62+.72*m.a)*(.80+.40*b2.b)*.86;
  c=mix(c,LATERITE*.62*(m.a*2.),smoothstep(.60,.76,b2.r+(m.a-.5)*.5)*.45*(1.-haut));
  G=vec3((t.rg*2.-1.)*1.25*pres*(1.-haut*.7)+(m.rg*2.-1.)*.55,0.);
  O=mix(1.,sat(t.b*1.25),.75*pres)*mix(1.,sat(m.b*1.3),.5);
  // Roche des pentes : projetée de côté, à deux échelles
  float roc=smoothstep(.24,.40,sl+(n2-.5)*.24+(b2.r-.5)*.14+(O-.8)*.1);
  if(roc>.01){
   bool ax=abs(N.x)+(n3-.5)*.4>abs(N.y);
   vec2 q=ax?P.yz:P.xz, qx=ax?Dx.yz:Dx.xz, qy=ax?Dy.yz:Dy.xz;
   vec4 r1=textureGrad(Roc,q*.125,qx*.125,qy*.125), r2=textureGrad(Roc,q*.029+.4,qx*.029,qy*.029);
   vec2 g=(r1.rg*2.-1.)*1.7+(r2.rg*2.-1.)*1.9;
   vec3 k=BASALTE*(r1.a*2.)*(.45+1.1*r2.a)*1.15; k=mix(k,k*vec3(1.5,1.15,.85),smoothstep(.45,.8,n4)*.6); k=mix(k,HERBE*.5,sat(N.z*1.4-.7)*smoothstep(.5,.7,b2.r)*.7);
   c=mix(c,k,roc); G=mix(G,ax?vec3(0.,g):vec3(g.x,0.,g.y),roc); O=mix(O,sat(r1.b*r2.b*1.7),roc); Rug=mix(Rug,.80,roc); Spe=mix(Spe,.12,roc);
  }
  // Forêts lointaines
  float loin=smoothstep(80.,210.,z)*(1.-roc)*(1.-lave)*(1.-ocre)*(1.-smoothstep(.1,.4,V.r))*(1.-smoothstep(112.,150.,hh))*smoothstep(2.,6.,h);
  if(loin>.01){vec4 k=LIS(Can,.0156,0.); c=mix(c,mix(FORET,HERBECLAIRE*.8,smoothstep(.4,.7,n2))*(k.a*2.)*(.35+.65*k.b),loin*.9); G=mix(G,vec3((k.rg*2.-1.)*1.7,0.),loin*.9); O=mix(O,k.b,loin*.8);}
  // Terre rouge
  if(ocre>.01){vec4 k=LIS(Ter,.333,0.); float w=sat(ocre*1.35-.35*O); c=mix(c,LATERITE*(k.a*2.)*(.62+.45*b2.g),w); G=mix(G,vec3((k.rg*2.-1.)*pres+(m.rg*2.-1.)*.3,0.),w); O=mix(O,k.b*1.25,w*pres); Rug=mix(Rug,.92,w);}
  // Rochers du bord de mer, puis sable
  float cote=(1.-plage)*(1.-smoothstep(1.2,5.,h+(n2-.5)*4.)), mou=1.-smoothstep(.18,.66,h+(n3-.5)*.16);
  if(cote>.01){vec4 k=LIS(Roc,.17,.2); c=mix(c,BASALTE*(k.a*2.)*1.05,cote); G=mix(G,vec3((k.rg*2.-1.)*1.9,0.),cote); O=mix(O,k.b*1.2,cote); Rug=mix(Rug,mix(.8,.22,mou),cote); Spe=mix(Spe,mix(.12,.45,mou),cote);}
  float sable=smoothstep(.36,.64,V.r+(n2-.5)*.30+(n3-.5)*.16+(.75-O)*.35)*(1.-smoothstep(10.,14.,h));
  if(sable>.01){
   vec4 s1=LIS(Sab,.333,0.), s2=LIS(Tra,.111,.2), s3=LIS(Sab,.061,.5); float sec=1.-mou;
   vec3 k=SABLE*.80*(s1.a*2.)*(.72+.56*s2.a)*(.80+.40*b2.b)*(.92+.16*n1);
   // Laisse de mer : algues et débris à la limite des vagues
   float al=smoothstep(.56,.74,b2.a*.7+s2.a*.4), e=(h-.80-(b2.g-.5)*.5)/.11; al*=exp(-e*e); k=mix(k,vec3(.10,.055,.028),al*.75);
   k*=mix(vec3(1.),vec3(.40,.42,.46),mou);
   c=mix(c,k,sable); G=mix(G,vec3((s1.rg*2.-1.)*.45*sec*pres+(s2.rg*2.-1.)*.30*sec*pres+(s3.rg*2.-1.)*.20*sec+(m.rg*2.-1.)*.16*sec,0.),sable);
   O=mix(O,mix(1.,sat(s1.b*s2.b*1.8),sec*pres),sable); Rug=mix(Rug,mix(.84,.12,mou),sable); Spe=mix(Spe,mix(.08,.5,mou),sable);
  }
  // Lave froide, fissures et coulées
  if(lave>.01){
   vec4 l1=LIS(Lav,.1667,0.), l2=LIS(Lav,.041,.3);
   c=mix(c,LAVEFROIDE*(l1.a*2.)*(.55+.9*l2.a),lave); G=mix(G,vec3((l1.rg*2.-1.)*1.7+(l2.rg*2.-1.)*1.2,0.),lave); O=mix(O,sat(l1.b*l2.b*1.8),lave); Rug=mix(Rug,.80,lave); Spe=mix(Spe,.05,lave);
   float creux=sat(1.15-l1.b*1.75), cr=b2.g*.6+LIS(Bru,.06,vec2(0.,T*.012)).b*.4, coulee=smoothstep(.42,.66,V.b+(n3-.5)*.35);
   vec3 chaud=mix(vec3(1.,.085,.004),vec3(1.,.44,.06),smoothstep(.42,.75,cr));
   float bat=.75+.25*sin(T*.8+n1*20.);
   Emi=chaud*(coulee*(.7+7.*smoothstep(.42,.66,cr)*sat(1.35-l1.b*.9))+lave*creux*creux*bat*(.10+smoothstep(.35,.75,b2.r)*2.+V.b*7.));
   c*=1.-coulee*.7;
  }
 } else {c=vec3(0.); G=vec3(0.);}
 // La route
 if(a<6.5){
  float s=UV.y, u=UV.x; vec4 g1=LIS(Bit,.5,0.), g2=LIS(Bit,.117,.4), k1=LIS(Bru,.19,.7), t2=LIS(Ter,.333,.1);
  float vib=sat((abs(K.x)-.3)*6.)*step(0.,K.x*u);
  if(roule<.5){
   vec3 bas=mix(LATERITE*.85,SABLE*.80,plage); bas=mix(bas,LAVEFROIDE*1.8,lave);
   float wb=1.-smoothstep(3.7,5.6,a+(b2.r-.5)*2.4+(t2.b-.72)*.8);
   c=mix(c,bas*(t2.a*2.)*(.7+.5*b2.g),wb); G=mix(G,vec3((t2.rg*2.-1.)*mix(.9,.5,plage),0.),wb); O=mix(O,t2.b*1.25,wb); Rug=mix(Rug,.92,wb); Emi*=1.-wb*.8;
  }
  // Bitume : gravillons, traces de roues, reprises et fissures colmatées
  float ro=(a-1.15)/.42, roues=exp(-ro*ro), usure=.72+.34*b2.b+.22*(k1.r-.5);
  vec3 b=mix(BITUME*1.05,LAVEFROIDE*2.4,lave*.6)*mix(1.,g1.a*2.,.85)*(.66+.68*g2.a)*usure*(1.+.20*roues);
  float ci=floor(s/17.), rx=fract(sin(ci*12.9898)*43758.5453), ry=fract(rx*57.31), rz=fract(rx*131.7);
  vec2 q=abs(vec2(u-(rx*4.2-2.1),s-(ci+.2+.6*ry)*17.))-vec2(.45+.75*ry,.7+2.6*rx); float dp=max(q.x,q.y)+(k1.g-.5)*.05, ex=step(.52,rz);
  b*=1.-ex*.36*(1.-smoothstep(-.02,.02+lu,dp)); float bo=ex*(1.-smoothstep(.015,.04+lu,abs(dp)));
  float fi=smoothstep(.86,.93,k1.a+(b2.a-.5)*.12)*smoothstep(.42,.62,b1.g+(b2.g-.5)*.3), joint=sat(max(bo,fi*.9));
  b=mix(b,BITUME*.13,joint*.85);
  float sab=sat(plage*.62*smoothstep(2.,3.5,a+(b2.r-.5)*1.8+(.62-g1.b)*1.4)); b=mix(b,SABLE*.72,sab);
  float peint=1.-smoothstep(.06,.06+lu,abs(a-3.02));
  peint=max(peint,(1.-smoothstep(.055,.055+lu,a))*step(fract(s/9.),.34));
  float tient=smoothstep(.34,.60,g1.b*.72+(k1.b-.5)*.9+(b2.g-.5)*.5+.20); peint*=tient*(1.-sab*.6);
  b=mix(b,CREME*.80*(.72+.5*g2.a),sat(peint)*.93);
  float bv=step(3.22,a)*vib; b=mix(b,(fract(s/2.4)<.5?ORANGE:CREME*.85)*(.7+.6*g2.a),bv*mix(1.,tient,.5));
  float petale=0.; vec3 pet=PETALE;
  if(K.y>.01){
   float dens=K.y*(.07+.62*smoothstep(1.7,3.5,a+(b2.r-.5)*2.6))*smoothstep(.22,.58,b2.b+.12);
   for(int i=0;i<2;++i){
    float ec=i==1?5.3:3.6; vec2 q=p*ec+float(i)*17.3, ce=floor(q); vec3 r=fract(sin(dot(ce,vec2(127.1,311.7))+vec3(0.,1.7,4.1))*43758.5453); float an=r.x*6.2832; vec2 o=fract(q)-.5-(r.yz-.5)*.52;
    o=vec2(o.x*cos(an)-o.y*sin(an),o.x*sin(an)+o.y*cos(an)); float la=max(.03,lu*ec), v=(1.-smoothstep(.15,.15+la,length(vec2(o.x,o.y*(1.7+o.x*2.4)))))*step(fract(r.x*57.3+r.y*13.7),dens);
    v=mix(v,dens*.06,sat(la*2.4-.6)); pet=mix(pet,mix(PETALE,ORANGE*1.25,step(.7,r.z))*(.75+.55*r.y),step(petale,v)*step(.01,v)); petale=max(petale,v);
   }
  }
  float fin=3.34+.30*(b2.g-.5)+.26*(k1.b-.5)+.10*(t2.b-.7); fin=mix(fin,3.78,vib);
  float mr=1.-smoothstep(fin,fin+.05+lu,a);
  c=mix(c,b*(1.-.35*(1.-smoothstep(0.,.10,fin-a))*(1.-vib)),mr); c=mix(c,pet,petale*.95);
  G=mix(G,vec3((g1.rg*2.-1.)*1.05*(1.-.45*peint)*(1.-joint)*(1.-.6*sab)*pres+(g2.rg*2.-1.)*.30,0.),mr); O=mix(O,sat(.35+g1.b*.85),mr);
  Rug=mix(Rug,mix(mix(.78,.64,roues*.6+.2*g2.a),.62,joint),mr); Spe=mix(Spe,mix(.13,.10,joint),mr); Emi*=1.-mr;
  // Mirage de chaleur, loin devant
  if(z>40.){
   float ras=dot(Cv,N), mir=(1.-smoothstep(.016,.046,ras))*smoothstep(40.,80.,z)*(1.-smoothstep(180.,320.,z));
   mir*=smoothstep(.40,.58,textureLod(Bru,vec2(s*.011+T*.02,u*.05+T*.04),0.).r*.6+textureLod(Bru,vec2(s*.03-T*.13,u*.08),0.).b*.4)*mr;
   c*=1.-.85*mir; Emi+=vec3(.46,.70,.68)*.75*mir; Rug=mix(Rug,.3,mir); G*=1.-mir;
  }
 }
 G-=N*dot(G,N); vec3 Nor=normalize(N-G); O=sat(O); Emi+=c*O*REB(N);
 sortie=rend(embrume(eclaire(c,Nor,Cv,P,N,Rug,Spe,O,vec3(0.),0)+Emi,P),1.);
}`, { Bru: 'bruits', Her: 'herbe', Ter: 'terre', Roc: 'roche', Can: 'canopee', Sab: 'sable', Tra: 'traces', Lav: 'lave', Bit: 'bitume' }, { side: FrontSide });
  }

  // ---------------------------------------------------------------- Mer
  mer() {
    return this.fait('mer', SOMMETS + `
in vec2 position, uv; out vec3 vP; out vec2 vU;
void main(){float d=uv.x; vec2 p=position; float A=(2.+9.*clamp(d/50.,0.,1.)+26.*smoothstep(190.,330.,d))*(1.-smoothstep(2200.,4000.,length(p)));
 vP=vec3(p,A*.01*(sin(dot(p,vec2(.051,.033))+T*.9)*.6+sin(dot(p,vec2(-.037,.071))+T*1.25)*.4)); vU=uv; gl_Position=ecran(vP);}`,
    LUMIERE + VOUTE + `
in vec3 vP; in vec2 vU; layout(location=0) out vec4 sortie;
#define LIS(t,k,o) textureGrad(t,p*(k)+(o),dx*(k),dy*(k))
vec2 tr(vec2 v){return vec2(v.x*.8-v.y*.6,v.x*.6+v.y*.8);}
vec2 rt(vec2 v){return vec2(v.x*.8+v.y*.6,v.y*.8-v.x*.6);}
#define TOU(t,k,o) textureGrad(t,tr(p)*(k)+(o),tr(dx)*(k),tr(dy)*(k))
void main(){
 vec3 P=vP, Cv=normalize(cameraPosition-P); vec2 p=P.xy, dx=dFdx(p), dy=dFdy(p); float d=vU.x, plage=vU.y, z=distance(P,cameraPosition);
 vec4 b1=LIS(Bru,.0030,0.), b2=LIS(Bru,.017,.4);
 float n1=b1.r, n2=b2.r, recif=215.+90.*(n1-.5), calme=1.-smoothstep(recif-60.,recif+20.,d);
 vec4 m1=LIS(Me,.023,vec2(.007,.012)*T), m2=TOU(Me,.071,vec2(-.019,.026)*T), m3=LIS(Me,.23,vec2(.060,-.047)*T), m4=TOU(Me,.0063,vec2(.0018,.0034)*T);
 vec2 g=(m1.rg*2.-1.)*mix(.42,.17,calme)+rt(m2.rg*2.-1.)*mix(.36,.24,calme)+(m3.rg*2.-1.)*.20+rt(m4.rg*2.-1.)*mix(.34,.10,calme);
 float dd=d+(n2-.5)*34.+g.x*16.;
 // Le fond se voit à travers l'eau : sable, puis lagon, corail, et le bleu du large
 vec3 c=mix(SABLE*.62,mix(TURQUOISE,EAUCLAIRE*.92,plage),smoothstep(-1.,4.5,d+g.y*3.));
 c=mix(c,LAGON*.88,smoothstep(2.,17.,dd)); c=mix(c,TURQUOISE*.80,smoothstep(24.,95.,dd));
 float corail=smoothstep(.54,.66,b2.b*.6+b2.g*.4+g.x*.25)*smoothstep(30.,64.,d)*(1.-smoothstep(recif-24.,recif,d));
 c=mix(c,PETROLE*.55,corail*.70); c=mix(c,PETROLE*.72,smoothstep(recif-8.,recif+50.,dd)); c=mix(c,PROFOND*.62,smoothstep(recif+40.,recif+230.,dd));
 // Lumière qui danse sur le fond
 float ca=min(LIS(Me,.105,vec2(.013,.018)*T).a,TOU(Me,.082,vec2(-.016,.012)*T).a);
 c*=1.+(smoothstep(.30,.85,ca)*1.5-.22)*(1.-smoothstep(4.,60.,d))*smoothstep(.10,.55,Cv.z)*smoothstep(.5,4.,d);
 // Écume : où elle naît (rivage, récif, rochers), et la dentelle qui la dessine
 float passe=smoothstep(.34,.52,b1.g), n3=b2.g, n4=m2.b*.4+b2.b*.6, e=(d-recif-5.*sin(T*.45+n2*12.))/9.;
 float ec=exp(-e*e)*passe*smoothstep(.30,.60,n3*.55+n4*.5)*1.05; e=(d-recif-28.+8.*sin(T*.3+n1*20.))/7.;
 ec=max(ec,exp(-e*e)*passe*.75*smoothstep(.42,.68,n4));
 float ph=fract(d/19.+T*.085+n2*.9);
 ec=max(ec,exp(-ph*9.)*(1.-smoothstep(9.,40.,d))*smoothstep(.30,.55,b2.b)*plage*.85);
 ec=max(ec,(1.-smoothstep(.3,2.6+1.8*sin(T*.7+n2*14.),d))*.95);
 ec=max(ec,(1.-plage)*(1.-smoothstep(1.5,9.+4.*sin(T*.9+n2*20.),d))*.85);
 ec=max(ec,(1.-calme)*smoothstep(.66,.80,m4.a*.35+b2.b*.75)*.42);
 ec=sat(ec)*(1.-smoothstep(500.,1100.,d));
 float dent=max(LIS(Me,.058,g*.06+vec2(.004,.006)*T).b,m3.b*.7), mou=smoothstep(1.02-ec,1.32-ec,dent*.80+.22);
 c=mix(c,vec3(.86,.90,.88),mou*.94); g*=mix(1.,.55,mou);
 vec3 Nor=normalize(vec3(-g,1.)), Emi=c*mix(.42,.12,mou);
 // Vu de loin, on ne voit que la face des vagues tournée vers nous : elle reflète le ciel plus haut que l'horizon.
 vec3 nr=normalize(vec3(-g*mix(.8,.35,sat(z/260.)),1.)), rv=reflect(-Cv,nr); rv.z=abs(rv.z)+mix(.03,.16,sat(z/500.)); rv=normalize(rv);
 float h=rv.z, ds=dot(rv,SOLEIL), a=acos(clamp(ds,-1.,1.)), fr=.02+.40*pow(1.-sat(dot(Cv,nr)),4.2);
 vec3 eau=voute(h,a); float az=atan(rv.y,rv.x)*.15915494+g.x*.012, fl=mix(2.,4.6,sat(z/220.)); // les vagues étirent et fondent le reflet des nuages
 vec4 n=(textureLod(Nua,vec2(az,1.-sqrt(h)),fl)+textureLod(Nua,vec2(az+.006,1.-sqrt(sat(h+.09))),fl)+textureLod(Nua,vec2(az-.007,1.-sqrt(sat(h+.22))),fl))/3.;
 eau=mix(eau,vec3(1.,.84,.64)*2.75*(n.r*n.r*2.6)*.62+vec3(.27,.43,.52)*n.g*.80,n.a*.8);
 vec3 re=eau*fr+vec3(1.,.74,.42)*(pow(sat(ds),700.)*26.+pow(sat(ds),48.)*.55)*(.25+fr*2.);
 Emi=mix(Emi*(1.-fr*.6)+re,Emi,mou);
 sortie=rend(embrume(eclaire(c*mix(.62,.95,mou),Nor,Cv,P,vec3(0.,0.,1.),1.,0.,1.,vec3(0.),0)+Emi,P),1.);
}`, { Me: 'mer', Bru: 'bruits', Nua: 'nuages' }, { side: DoubleSide });
  }

  // ---------------------------------------------------------------- Ciel, lac de lave, fumée du volcan
  /** Un seul triangle qui couvre l'image, au fond. sansSoleil : pour les reflets. */
  ciel(sansSoleil = false) {
    return this.fait('ciel', TETE + `uniform mat3 rayons; in vec2 position; out vec3 vD; void main(){vD=rayons*vec3(position,1.); gl_Position=vec4(position,1.,1.);}`,
    TETE + VOUTE + `
in vec3 vD; layout(location=0) out vec4 sortie;
void main(){
 vec3 d=normalize(vD); float h=sat(d.z), a=acos(clamp(dot(d,SOLEIL),-1.,1.)); vec3 c=voute(h,a);
 float r=a/.062, w=.05;
 c=mix(c,MOUTARDE*1.75,.20*(1.-smoothstep(1.55,1.55+w,r))); c=mix(c,ORANGE*2.3,.15*smoothstep(1.55,1.55+w,r)*(1.-smoothstep(2.15,2.15+w,r))); c=mix(c,TERRA*1.35,.12*smoothstep(2.15,2.15+w,r)*(1.-smoothstep(2.85,2.85+w,r)));
 vec2 q=d.xy/(d.z+.16), ro=vec2(dot(q,vec2(.86,.50)),dot(q,vec2(-.50,.86)));
 float ci=textureLod(Bru,ro*vec2(.030,.115)+T*.0003,0.).r*.55+textureLod(Bru,ro*vec2(.085,.36)+T*.0005,0.).g*.30+textureLod(Bru,ro*vec2(.27,.75),0.).b*.15;
 c=mix(c,vec3(.93,.90,.84)*(.90+.8*exp(-a*2.4)),smoothstep(.50,.74,ci)*smoothstep(.08,.40,h)*.40);
 ${sansSoleil ? '' : 'c+=vec3(1.,.84,.58)*exp(-max(0.,a-.0135)*230.)*24.;'}
 vec2 uv=vec2(atan(d.y,d.x)*.15915494,1.-sqrt(h)); uv+=(textureLod(Bru,uv*vec2(6.,3.)+T*.0009,0.).rg-.5)*vec2(.0016,.0030);
 vec4 n=textureLod(Nua,uv,0.);
 vec3 k=vec3(1.,.84,.64)*2.75*(n.r*n.r*2.6)*.62+vec3(.27,.43,.52)*n.g*.80+vec3(.30,.20,.10)*(1.-n.g)*.35;
 k=mix(k,c,n.b); c=mix(c,k,n.a);
 ${sansSoleil ? 'if(d.z<0.) c=vec3(.44,.33,.20); sortie=vec4(c,1.);' : 'c=max(c,vec3(0.)); sortie=vec4(c/(1.+max(c.r,max(c.g,c.b))),1.);'}
}`, { Bru: 'bruits', Nua: 'nuages' }, { depthTest: !sansSoleil, depthWrite: false, side: DoubleSide });
  }

  // ---------------------------------------------------------------- Lots : plantes, objets, corps
  /** Un lot a deux matières : celle de l'image, et une très simple pour les cartes d'ombre. points = '' : pour les ombres. */
  lot(nom, sommets, points, L, plus = {}) {
    return u => this.fait(nom, GROUPE + SOMMETS + LOT + sommets, points, L, { ...plus, uniforms: { ...u, ...plus.uniforms } });
  }

  /** Troncs, tiges, fruits et rochers. */
  vegetal() {
    const S = ombre => `
in vec4 position, couleur; in vec4 divers;
${ombre ? '' : 'out vec3 vP, vN, vW; out vec4 vC; flat out vec3 vB;'}
void main(){vec2 e=exemplaire(); vec4 A,Q; place(e.x,A,Q); vec3 W=A.xyz+tourne(Q,position.xyz*pas)*(A.w*e.y), P=W; P+=distance(P,cameraPosition)<90.?vent(W,divers.x/8.):vec3(0.);
${ombre ? '' : 'vP=P; vW=W*100.; vN=tourne(Q,octa(position.w)); vC=vec4(linearise(couleur.rgb),couleur.a); vB=vec3(divers.y/100.,divers.z,fract(sin(e.x*12.9898)*43758.5453));'}
gl_Position=ecran(P);}`;
    return {
      matiere: this.lot('vegetal', S(false), LUMIERE + GRAIN + `
in vec3 vP, vN, vW; in vec4 vC; flat in vec3 vB; layout(location=0) out vec4 sortie;
void main(){vec3 V=normalize(cameraPosition-vP), N=normalize(vN), c=vC.rgb, G; if(!gl_FrontFacing) N=-N; float Rg=vC.a, O, R=vB.z;
 c*=.80+.38*R; c=mix(c,c*vec3(1.30,1.05,.55),fract(R*7.31)*.5*step(.001,vB.x));
 grain(vW,N,vB.y,c,Rg,G,O); vec3 n=normalize(N-G);
 sortie=rend(embrume(eclaire(c,n,V,vP,N,Rg,.09,O,c*vB.x*.85,1)+c*O*REB(N),vP),1.);}`,
      { Bru: 'bruits', Boi: 'bois', Toi: 'toile', Eco: 'ecorce', Ter: 'terre', Roc: 'roche' }, { side: DoubleSide }),
      ombre: this.lot('vegetal-ombre', S(true), OMBRE, {}, { side: DoubleSide, colorWrite: false }),
    };
  }

  /** Feuillage découpé dans la planche : la normale vient du sommet (forme de la couronne) et de chaque feuille. */
  feuilles() {
    const S = ombre => `
in vec4 position, couleur; in vec4 divers, sens; in vec2 uv; out vec2 vU;
${ombre ? '' : 'out vec3 vP, vN, vX; out vec4 vC; flat out float vR; out float vL, vM;'}
void main(){vec2 e=exemplaire(); vec4 A,Q; place(e.x,A,Q); vec3 P=A.xyz+tourne(Q,position.xyz*pas)*(A.w*e.y); P+=distance(P,cameraPosition)<90.?vent(P,divers.x/8.):vec3(0.); vU=uv/8192.;
${ombre ? '' : 'vP=P; vN=tourne(Q,octa(position.w)); vX=tourne(Q,octa(sens.x*256.+sens.y)); vC=vec4(linearise(couleur.rgb),couleur.a); vL=divers.y/100.; vM=divers.z*2.-1.; vR=fract(sin(e.x*12.9898)*43758.5453);'}
gl_Position=ecran(P);}`;
    // Au loin, les petites tailles de l'image rognent les feuilles : on regonfle leur découpe.
    const DECOUPE = `float decoupe(float a,vec2 u){vec2 x=dFdx(u)*2048., y=dFdy(u)*2048.; return a*(1.+.25*max(0.,.5*log2(max(dot(x,x),dot(y,y)))));}\n`;
    return {
      matiere: this.lot('feuilles', S(false), LUMIERE + DECOUPE + `
in vec2 vU; in vec3 vP, vN, vX; in vec4 vC; flat in float vR; in float vL, vM; layout(location=0) out vec4 sortie;
void main(){vec4 f=texture(Fe,vU); float al=decoupe(f.a,vU), k0=(al-.42)/max(fwidth(al),1e-4)+.5; if(k0<=0.) discard;
 vec4 n=texture(Fn,vU); vec3 V=normalize(cameraPosition-vP); float R=vR, A=vC.a;
 vec3 k=f.rgb*vC.rgb*2.; k*=.80+.40*R; k=mix(k,k*vec3(1.25,1.06,.62),fract(R*7.31)*.45);
 vec3 N0=normalize(vN), X=normalize(vX-N0*dot(vX,N0)), Y=cross(N0,X)*vM; vec2 s=(n.rg*2.-1.)*.85;
 vec3 N=normalize(N0+s.x*X+s.y*Y); float O=A*n.b;
 vec3 sss=k*vec3(1.25,1.12,.55)*n.a*vL*A;
 sortie=rend(embrume(eclaire(k*mix(.5,1.,O),N,V,vP,N0,mix(.62,.42,n.b),.07,O,sss,1)+k*O*REB(N),vP),min(k0,1.));}`,
      { Fe: 'feuilles', Fn: 'feuillesn' }, { side: DoubleSide, alphaToCoverage: true }),
      ombre: this.lot('feuilles-ombre', S(true), TETE + `in vec2 vU; void main(){if(texture(Fe,vU).a<.42) discard;}`, { Fe: 'feuilles' }, { side: DoubleSide, colorWrite: false }),
    };
  }

  /** Objets, et corps des gens : ceux-ci ont en plus un chemin vers la pose suivante et trois matières à eux (8 peau, 9 tissu, 10 cheveux). */
  objets(corps = false) {
    const S = ombre => `
in vec4 position, couleur; ${corps ? 'in vec4 chemin; in vec2 uv;' : 'in vec4 divers;'}
${ombre ? '' : 'out vec3 vP, vN, vW, vV; out vec4 vC; flat out vec4 vQ; flat out float vG; out float vL;' + (corps ? ' out vec2 vU;' : '')}
void main(){vec2 e=exemplaire(); vec4 A,Q; place(e.x,A,Q); vec3 L=position.xyz*pas${corps ? '+chemin.xyz*.001*e.y' : ''}, P=A.xyz+tourne(Q,L)*A.w; ${corps ? '' : 'if(divers.x>0.&&distance(P,cameraPosition)<120.) P+=vent(P,divers.x/8.);'}
${ombre ? '' : `vP=P; vW=position.xyz*pas*100.; vN=octa(position.w); vC=vec4(linearise(couleur.rgb),couleur.a); vQ=Q; vV=tourne(vec4(-Q.xyz,Q.w),cameraPosition-P); ${corps ? 'vG=chemin.w; vL=0.; vU=uv/512.;' : 'vG=divers.z; vL=divers.y/100.;'}`}
gl_Position=ecran(P);}`;
    const PEAU = corps ? `
 if(vG>7.5&&vG<10.5){
  // Repère du membre : U en fait le tour, V suit sa longueur
  vec3 Dx=dFdx(vW), Dy=dFdy(vW), l0=normalize(vV); vec2 UV=vU, gx=dFdx(UV), gy=dFdy(UV);
  vec3 py=cross(Dy,N), px=cross(N,Dx), Tu=py*gx.x+px*gy.x, Tv=py*gx.y+px*gy.y; float k=inversesqrt(max(1e-12,max(dot(Tu,Tu),dot(Tv,Tv)))); Tu*=k; Tv*=k;
  vec2 s=vec2(0.), v2=UV*vec2(1.,.37)+vec2(0.,.31), x2=gx*vec2(1.,.37), y2=gy*vec2(1.,.37); float ras=1.-sat(dot(N,l0)), Spe; vec3 Sss; O=1.; ras=ras*ras*ras;
  if(vG<8.5){
   vec4 t=textureGrad(Pe,UV,gx,gy), l=textureGrad(Pe,v2,x2,y2);
   float vie=t.a*.5+l.a*.5; s=(t.rg*2.-1.)*.42+(l.rg*2.-1.)*.25;
   c*=mix(1.,vie*2.,.55); c=mix(c,c*vec3(1.10,.86,.80),sat((l.a-.5)*3.2)); O=mix(1.,sat(t.b*1.35),.45);
   // Peau au soleil : un peu de sueur sur les reliefs, un duvet clair en lumière rasante
   Rg=mix(.60,.40,smoothstep(.44,.62,l.a+(t.b-.72)*.25)); Spe=.24; c*=1.+.16*ras; Sss=c*vec3(.34,.15,.09);
  }else if(vG<9.5){
   vec4 t=textureGrad(Je,UV,gx,gy), l=textureGrad(Je,v2,x2,y2);
   s=(t.rg*2.-1.)*.40+(l.rg*2.-1.)*vec2(.26,.36); c*=mix(1.,t.a*2.,.7)*mix(1.,l.a*2.,.18); O=mix(1.,sat(l.b*t.b*1.9),.35);
   Rg=mix(Rg,.72,.5); Spe=.10; c*=1.+.38*ras; Sss=c*.06;
  }else{
   vec2 h1=vec2(2.,.55), h2=vec2(3.,.31); vec4 t=textureGrad(Ch,UV*h1,gx*h1,gy*h1), l=textureGrad(Ch,UV*h2+.4,gx*h2,gy*h2);
   s=(t.rg*2.-1.)*vec2(.95,.35)+(l.rg*2.-1.)*vec2(.6,.2); c*=mix(1.,t.a*2.,.9)*mix(1.,l.a*2.,.5); O=mix(1.,sat(t.b*1.3),.7); Rg=.44; Spe=.36; Sss=c*.25;
  }
  vec3 n=normalize(tourne(vQ,normalize(N-s.x*Tu-s.y*Tv)));
  // Un peu plus de clarté sur les gens à l'ombre : on doit lire les visages.
  sortie=rend(embrume(eclaire(c,n,V,vP,tourne(vQ,N),Rg,Spe,O,Sss,2)+c*O*REB(n)*(vG<8.5?vec3(.98,1.22,1.36):vec3(1.4)),vP),1.); return;
 }` : '';
    return {
      matiere: this.lot(corps ? 'corps' : 'objets', S(false), LUMIERE + GRAIN + `
in vec3 vP, vN, vW, vV; in vec4 vC; flat in vec4 vQ; flat in float vG; in float vL; ${corps ? 'in vec2 vU;' : ''} layout(location=0) out vec4 sortie;
vec3 tourne(vec4 q,vec3 v){vec3 t=2.*cross(q.xyz,v); return v+q.w*t+cross(q.xyz,t);}
void main(){vec3 V=normalize(cameraPosition-vP), N=normalize(vN), c=vC.rgb, G; if(!gl_FrontFacing) N=-N; float Rg=vC.a, O;${PEAU}
 grain(vW,N,vG,c,Rg,G,O); vec3 n=normalize(tourne(vQ,N-G));
 sortie=rend(embrume(eclaire(c,n,V,vP,tourne(vQ,N),Rg,${corps ? '.35' : '.22'},O,vec3(0.),0)+c*vL+c*O*REB(n),vP),1.);}`,
      { Bru: 'bruits', Boi: 'bois', Toi: 'toile', Eco: 'ecorce', Ter: 'terre', Roc: 'roche', ...(corps ? { Pe: 'peau', Je: 'jersey', Ch: 'cheveux' } : {}) }, { side: DoubleSide }),
      ombre: this.lot(corps ? 'corps-ombre' : 'objets-ombre', S(true), OMBRE, {}, { side: DoubleSide, colorWrite: false }),
    };
  }

  lave() {
    return this.lot('lave', `in vec4 position; out vec3 vP; void main(){vec2 e=exemplaire(); vec4 A,Q; place(e.x,A,Q); vP=A.xyz+tourne(Q,position.xyz*pas)*A.w; gl_Position=ecran(vP);}`, LUMIERE + `
in vec3 vP; layout(location=0) out vec4 sortie;
void main(){vec2 p=vP.xy, dx=dFdx(p), dy=dFdy(p);
 vec4 b=textureGrad(Bru,p*.013+vec2(T*.0021,0.),dx*.013,dy*.013), l=textureGrad(Lav,p*.045+(b.rg-.5)*.22+vec2(T*.0035,T*.0022),dx*.045,dy*.045);
 float f=sat(1.25-l.b*1.55), ch=smoothstep(.42,.66,b.g*.6+b.b*.4+sin(T*.25+b.r*18.)*.05);
 vec3 e=mix(vec3(.045,.012,.008)*(l.a*2.),vec3(1.6,.12,.008),smoothstep(.15,.5,f+ch*.25)); e=mix(e,vec3(7.,1.5,.14),smoothstep(.45,.85,f*.7+ch*.55)); e=mix(e,vec3(13.,6.,1.3),smoothstep(.85,1.15,f*.6+ch*.75));
 sortie=rend(embrume(e,vP),1.);}`, { Bru: 'bruits', Lav: 'lave' }, { side: DoubleSide });
  }

  /** Panache : des volumes aux bords fondus, éclairés par le soleil et rougis par le cratère. */
  fumee() {
    return this.lot('fumee', `in vec4 position; out vec3 vP, vN; void main(){vec2 e=exemplaire(); vec4 A,Q; place(e.x,A,Q); vP=A.xyz+tourne(Q,position.xyz*pas)*A.w; vN=tourne(Q,octa(position.w)); gl_Position=ecran(vP);}`, LUMIERE + `
in vec3 vP, vN; layout(location=0) out vec4 sortie;
void main(){vec3 N=normalize(vN), Cv=normalize(cameraPosition-vP); float f=sat(dot(N,Cv)), z=vP.z; vec2 q=vec2(dot(vP.xy,normalize(vec2(Cv.y,-Cv.x))),z);
 vec4 a=texture(Bru,q*.0045+vec2(T*.004,-T*.006)), b=texture(Bru,q*.017+vec2(-T*.008,-T*.012));
 float d=a.r*.45+b.r*.30+b.b*.25, Opa=smoothstep(.02,.75,f)*smoothstep(.34,.62,d+f*.22)*sat((z-285.)/60.)*.62;
 float l=sat(dot(N,SOLEIL)*.45+.5+(d-.5)*.9); vec3 c=mix(vec3(.20,.21,.23),vec3(1.,.80,.62)*1.02,l)+vec3(1.6,.32,.05)*exp(-(z-300.)/55.)*(1.-l*.5);
 sortie=rend(embrume(c,vP),Opa);}`, { Bru: 'bruits' }, { side: FrontSide, transparent: true, depthWrite: false });
  }
}
const OMBRE = 'precision mediump float; void main(){}';
// Le dessin groupé : Chrome, Edge et Safari le connaissent ; Firefox non, lot.js fait alors un appel par forme.
const GROUPE = '#ifdef GL_ANGLE_multi_draw\n#extension GL_ANGLE_multi_draw : require\n#endif\n';
