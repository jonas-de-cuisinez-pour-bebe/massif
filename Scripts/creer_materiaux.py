# Cree les materiaux de Massif. Les couleurs viennent de la maquette ; les images de matiere sont calculees
# par Atelier/textures.cpp et Atelier/nuages.cpp (dossier Art), puis importees ici. Se lance avec Scripts/matieres.sh.
import os
import unreal
MEL, EAL, MP = unreal.MaterialEditingLibrary, unreal.EditorAssetLibrary, unreal.MaterialProperty
CT, SM, BM = unreal.CustomMaterialOutputType, unreal.MaterialShadingModel, unreal.BlendMode
F1, F2, F3 = CT.CMOT_FLOAT1, CT.CMOT_FLOAT2, CT.CMOT_FLOAT3
DIR, TEX = '/Game/Materials', '/Game/Textures'
ART = os.environ.get('MSF_ART') or os.path.join(os.path.dirname(os.path.dirname(os.path.abspath(__file__))), 'Art')
LIN, COL = unreal.MaterialSamplerType.SAMPLERTYPE_LINEAR_COLOR, unreal.MaterialSamplerType.SAMPLERTYPE_COLOR


def lin(h):
    f = lambda v: v / 12.92 if v <= 0.04045 else ((v + 0.055) / 1.055) ** 2.4
    return 'float3(%.4f,%.4f,%.4f)' % tuple(f(int(h[i:i + 2], 16) / 255) for i in (0, 2, 4))


COUL = {k: lin(v) for k, v in dict(
    CREME='F4E9D5', BITUME='55463C', LATERITE='A9532E', SABLE='F3CF98', BASALTE='3B2F2A', LAVEFROIDE='241B19',
    HERBE='5F7F1C', HERBECLAIRE='8A9A2E', OLIVE='B79A2C', MOUTARDE='E3A72F', TERRA='D98A6A', ORANGE='C8450F', BOIS='4A2A1C',
    EAUCLAIRE='A5EBDB', LAGON='56D6C6', TURQUOISE='22B5AC', PETROLE='1A7480', PROFOND='0E4B66', PETALE='D9331A',
    FORET='3F6A1E').items()}

# Le sable et la terre au soleil renvoient une lumiere chaude dans les ombres, surtout par en dessous.
REB = '#define REB(n) (float3(0.36,0.17,0.07)*(0.70-0.35*(n).z))\n'
# Le ciel sans ses nuages, tel que le voit une direction d : pour la voute et pour ce que la mer en reflete.
VOUTE = '''float3 c=lerp(float3(0.58,0.77,0.75),float3(0.085,0.42,0.54),pow(smoothstep(-0.01,0.27,h),0.60));
c=lerp(c,float3(0.014,0.155,0.300),pow(smoothstep(0.10,0.95,h),0.75));
c=lerp(c,float3(0.98,0.72,0.50),exp(-h*17)*(0.26+0.50*exp(-a*1.1)));
c+=float3(1.0,0.60,0.28)*(exp(-a*6.0)*0.46+exp(-a*1.8)*0.12);
'''

# ------------------------------------------------------------------ Images
IMAGES = {}
SEULS = [x for x in os.environ.get('MSF_SEULS', '').split(',') if x]


def image(nom, srgb=False, alpha=0.0, bord=False):
    src, path = f'{ART}/{nom}.tga', f'{TEX}/{nom}'
    fichier = unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_content_dir()) + f'Textures/{nom}.uasset'
    if not EAL.does_asset_exist(path) or os.path.getmtime(src) > os.path.getmtime(fichier):
        t = unreal.AssetImportTask()
        for k, v in dict(filename=src, destination_path=TEX, destination_name=nom, automated=True, replace_existing=True, save=False).items():
            t.set_editor_property(k, v)
        unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks([t])
        x = EAL.load_asset(path)
        for k, v in dict(srgb=srgb, compression_settings=unreal.TextureCompressionSettings.TC_BC7, never_stream=True,
                         lod_group=unreal.TextureGroup.TEXTUREGROUP_WORLD).items():
            x.set_editor_property(k, v)
        if alpha:
            x.set_editor_property('do_scale_mips_for_alpha_coverage', True)
            x.set_editor_property('alpha_coverage_thresholds', unreal.Vector4(0, 0, 0, alpha))
        if bord:
            x.set_editor_property('address_y', unreal.TextureAddress.TA_CLAMP)
        EAL.save_asset(path, only_if_is_dirty=False)
        unreal.log(f'MSF image {nom} : {x.blueprint_get_size_x()} x {x.blueprint_get_size_y()}')
    IMAGES[nom] = (EAL.load_asset(path), COL if srgb else LIN)


for n in ('Bruits', 'Bitume', 'Sable', 'Traces', 'Herbe', 'Terre', 'Roche', 'Lave', 'Canopee', 'Ecorce', 'Mer', 'Bois', 'Toile', 'FeuillesN', 'Peau', 'Jersey', 'Cheveux'):
    image('T_' + n)
image('T_Feuilles', srgb=True, alpha=0.42)
image('T_Nuages', bord=True)

# ------------------------------------------------------------------ Sol et route
# Chaque matiere apporte une couleur, une pente (vecteur 3D), un creux et une rugosite ; elles se recouvrent dans l'ordre.
SOL = REB + '''
float3 N=normalize(Nw), Dx=ddx(P)*0.01, Dy=ddy(P)*0.01, W=P*0.01;
float2 p=W.xy, dx=Dx.xy, dy=Dy.xy; float h=W.z, a=abs(UV.x), z=Z*0.01, lu=max(fwidth(UV.x),0.004);
#define LIS(t,k,o) t.SampleGrad(BruSampler,p*(k)+(o),dx*(k),dy*(k))
float4 b1=LIS(Bru,0.0040,0.0), b2=LIS(Bru,0.047,0.31), m=LIS(Ter,0.052,0.17);
float n1=b1.r, n2=b1.b, n3=b2.g, n4=b2.b, pres=1-smoothstep(30,150,z);
float hh=h+(n1-0.5)*46+(n2-0.5)*16+(b2.r-0.5)*6, sl=1-N.z, plage=saturate(V.r*1.6-0.3);
float lave=smoothstep(0.35,0.6,V.g+(n2-0.5)*0.6+(n3-0.5)*0.2), ocre=smoothstep(0.35,0.75,V.a+(n2-0.5)*0.5+(n3-0.5)*0.3);
// Herbe, et les etages colores de la maquette
float4 t=LIS(Her,0.417,0.0);
float3 c=lerp(HERBE,HERBECLAIRE,smoothstep(0.38,0.64,n1*0.45+b1.g*0.3+b2.r*0.25));
c=lerp(c,HERBE*0.72,smoothstep(26,38,hh));
c=lerp(c,OLIVE,smoothstep(88,108,hh));
c=lerp(c,MOUTARDE,smoothstep(122,142,hh));
c=lerp(c,TERRA,smoothstep(158,180,hh));
c=lerp(c,ORANGE,smoothstep(202,224,hh));
c=lerp(c,BOIS,smoothstep(250,276,hh));
float haut=smoothstep(150,200,hh);
c*=lerp(t.a*2,1,0.12)*(0.62+0.72*m.a)*(0.80+0.40*b2.b)*0.86;
c=lerp(c,LATERITE*0.62*(m.a*2),smoothstep(0.60,0.76,b2.r+(m.a-0.5)*0.5)*0.45*(1-haut));
float3 G=float3((t.rg*2-1)*1.25*pres*(1-haut*0.7)+(m.rg*2-1)*0.55,0);
float O=lerp(1,saturate(t.b*1.25),0.75*pres)*lerp(1,saturate(m.b*1.3),0.5);
Rug=0.86; Spe=0.07; Emi=0; // sous 0.25, le reflet a contre-jour s'eteint aussi : sinon le sol blanchit face au soleil
// Roche des pentes : projetee de cote, a deux echelles
float roc=smoothstep(0.24,0.40,sl+(n2-0.5)*0.24+(b2.r-0.5)*0.14+(O-0.8)*0.1);
[branch] if(roc>0.01)
{
 bool ax=abs(N.x)+(n3-0.5)*0.4>abs(N.y);
 float2 q=ax?W.yz:W.xz, qx=ax?Dx.yz:Dx.xz, qy=ax?Dy.yz:Dy.xz;
 float4 r1=Roc.SampleGrad(BruSampler,q*0.125,qx*0.125,qy*0.125), r2=Roc.SampleGrad(BruSampler,q*0.029+0.4,qx*0.029,qy*0.029);
 float2 g=(r1.rg*2-1)*1.7+(r2.rg*2-1)*1.9;
 float3 k=BASALTE*(r1.a*2)*(0.45+1.1*r2.a)*1.15; k=lerp(k,k*float3(1.5,1.15,0.85),smoothstep(0.45,0.8,n4)*0.6); k=lerp(k,HERBE*0.5,saturate(N.z*1.4-0.7)*smoothstep(0.5,0.7,b2.r)*0.7);
 c=lerp(c,k,roc); G=lerp(G,ax?float3(0,g.x,g.y):float3(g.x,0,g.y),roc); O=lerp(O,saturate(r1.b*r2.b*1.7),roc); Rug=lerp(Rug,0.80,roc); Spe=lerp(Spe,0.12,roc);
}
// Forets lointaines
float loin=smoothstep(80,210,z)*(1-roc)*(1-lave)*(1-ocre)*(1-smoothstep(0.1,0.4,V.r))*(1-smoothstep(112,150,hh))*smoothstep(2,6,h);
[branch] if(loin>0.01) { float4 k=LIS(Can,0.0156,0.0); c=lerp(c,lerp(FORET,HERBECLAIRE*0.8,smoothstep(0.4,0.7,n2))*(k.a*2)*(0.35+0.65*k.b),loin*0.9); G=lerp(G,float3((k.rg*2-1)*1.7,0),loin*0.9); O=lerp(O,k.b,loin*0.8); }
// Terre rouge
[branch] if(ocre>0.01) { float4 k=LIS(Ter,0.333,0.0); float w=saturate(ocre*1.35-0.35*O); c=lerp(c,LATERITE*(k.a*2)*(0.62+0.45*b2.g),w); G=lerp(G,float3((k.rg*2-1)*1.0*pres+(m.rg*2-1)*0.3,0),w); O=lerp(O,k.b*1.25,w*pres); Rug=lerp(Rug,0.92,w); }
// Rochers du bord de mer, puis sable
float cote=(1-plage)*(1-smoothstep(1.2,5.0,h+(n2-0.5)*4)), mou=1-smoothstep(0.18,0.66,h+(n3-0.5)*0.16);
[branch] if(cote>0.01) { float4 k=LIS(Roc,0.17,0.2); c=lerp(c,BASALTE*(k.a*2)*1.05,cote); G=lerp(G,float3((k.rg*2-1)*1.9,0),cote); O=lerp(O,k.b*1.2,cote); Rug=lerp(Rug,lerp(0.8,0.22,mou),cote); Spe=lerp(Spe,lerp(0.12,0.45,mou),cote); }
float sable=smoothstep(0.36,0.64,V.r+(n2-0.5)*0.30+(n3-0.5)*0.16+(0.75-O)*0.35)*(1-smoothstep(10,14,h));
[branch] if(sable>0.01)
{
 float4 s1=LIS(Sab,0.333,0.0), s2=LIS(Tra,0.111,0.2), s3=LIS(Sab,0.061,0.5); float sec=1-mou;
 float3 k=SABLE*0.80*(s1.a*2)*(0.72+0.56*s2.a)*(0.80+0.40*b2.b)*(0.92+0.16*n1);
 // Laisse de mer : algues et debris a la limite des vagues
 float al=smoothstep(0.56,0.74,b2.a*0.7+s2.a*0.4)*exp(-pow((h-0.80-(b2.g-0.5)*0.5)/0.11,2)); k=lerp(k,float3(0.10,0.055,0.028),al*0.75);
 k*=lerp(1,float3(0.40,0.42,0.46),mou);
 c=lerp(c,k,sable); G=lerp(G,float3((s1.rg*2-1)*0.45*sec*pres+(s2.rg*2-1)*0.30*sec*pres+(s3.rg*2-1)*0.20*sec+(m.rg*2-1)*0.16*sec,0),sable);
 O=lerp(O,lerp(1,saturate(s1.b*s2.b*1.8),sec*pres),sable); Rug=lerp(Rug,lerp(0.84,0.12,mou),sable); Spe=lerp(Spe,lerp(0.08,0.5,mou),sable);
}
// Lave froide, fissures et coulees
[branch] if(lave>0.01)
{
 float4 l1=LIS(Lav,0.1667,0.0), l2=LIS(Lav,0.041,0.3);
 c=lerp(c,LAVEFROIDE*(l1.a*2)*(0.55+0.9*l2.a),lave); G=lerp(G,float3((l1.rg*2-1)*1.7+(l2.rg*2-1)*1.2,0),lave); O=lerp(O,saturate(l1.b*l2.b*1.8),lave); Rug=lerp(Rug,0.80,lave); Spe=lerp(Spe,0.05,lave);
 float creux=saturate(1.15-l1.b*1.75), cr=b2.g*0.6+Bru.SampleGrad(BruSampler,p*0.06+float2(0,T*0.012),dx*0.06,dy*0.06).b*0.4, coulee=smoothstep(0.42,0.66,V.b+(n3-0.5)*0.35);
 float3 chaud=lerp(float3(1.0,0.085,0.004),float3(1.0,0.44,0.06),smoothstep(0.42,0.75,cr));
 float bat=0.75+0.25*sin(T*0.8+n1*20);
 Emi=chaud*(coulee*(0.7+7*smoothstep(0.42,0.66,cr)*saturate(1.35-l1.b*0.9))+lave*pow(creux,2)*bat*(0.10+smoothstep(0.35,0.75,b2.r)*2.0+V.b*7));
 c*=1-coulee*0.7;
}
// La route
[branch] if(a<6.5)
{
 float s=UV.y, u=UV.x; float4 g1=LIS(Bit,0.5,0.0), g2=LIS(Bit,0.117,0.4), k1=LIS(Bru,0.19,0.7), t2=LIS(Ter,0.333,0.1);
 float vib=saturate((abs(K.x)-0.3)*6)*step(0,K.x*u);
 float3 bas=lerp(LATERITE*0.85,SABLE*0.80,plage); bas=lerp(bas,LAVEFROIDE*1.8,lave);
 float wb=1-smoothstep(3.7,5.6,a+(b2.r-0.5)*2.4+(t2.b-0.72)*0.8);
 c=lerp(c,bas*(t2.a*2)*(0.7+0.5*b2.g),wb); G=lerp(G,float3((t2.rg*2-1)*lerp(0.9,0.5,plage),0),wb); O=lerp(O,t2.b*1.25,wb); Rug=lerp(Rug,0.92,wb); Emi*=1-wb*0.8;
 // Bitume : gravillons, traces de roues, reprises et fissures colmatees
 float roues=exp(-pow((a-1.15)/0.42,2)), usure=0.72+0.34*b2.b+0.22*(k1.r-0.5);
 float3 b=lerp(BITUME*1.05,LAVEFROIDE*2.4,lave*0.6)*lerp(1,g1.a*2,0.85)*(0.66+0.68*g2.a)*usure*(1+0.20*roues);
 float ci=floor(s/17.0), rx=frac(sin(ci*12.9898)*43758.5453), ry=frac(rx*57.31), rz=frac(rx*131.7);
 float2 q=abs(float2(u-(rx*4.2-2.1),s-(ci+0.2+0.6*ry)*17.0))-float2(0.45+0.75*ry,0.7+2.6*rx); float dp=max(q.x,q.y)+(k1.g-0.5)*0.05, ex=step(0.52,rz);
 b*=1-ex*0.36*(1-smoothstep(-0.02,0.02+lu,dp)); float bord=ex*(1-smoothstep(0.015,0.04+lu,abs(dp)));
 float fi=smoothstep(0.86,0.93,k1.a+(b2.a-0.5)*0.12)*smoothstep(0.42,0.62,b1.g+(b2.g-0.5)*0.3); float joint=saturate(max(bord,fi*0.9));
 b=lerp(b,BITUME*0.13,joint*0.85);
 float sab=saturate(plage*0.62*smoothstep(2.0,3.5,a+(b2.r-0.5)*1.8+(0.62-g1.b)*1.4)); b=lerp(b,SABLE*0.72,sab);
 float peint=1-smoothstep(0.06,0.06+lu,abs(a-3.02));
 peint=max(peint,(1-smoothstep(0.055,0.055+lu,a))*step(frac(s/9.0),0.34));
 float tient=smoothstep(0.34,0.60,g1.b*0.72+(k1.b-0.5)*0.9+(b2.g-0.5)*0.5+0.20); peint*=tient*(1-sab*0.6);
 b=lerp(b,CREME*0.80*(0.72+0.5*g2.a),saturate(peint)*0.93);
 float bv=step(3.22,a)*vib; b=lerp(b,(frac(s/2.4)<0.5?ORANGE:CREME*0.85)*(0.7+0.6*g2.a),bv*lerp(1,tient,0.5));
 float petale=0; float3 pet=PETALE;
 [branch] if(K.y>0.01)
 {
  float dens=K.y*(0.07+0.62*smoothstep(1.7,3.5,a+(b2.r-0.5)*2.6))*smoothstep(0.22,0.58,b2.b+0.12);
  for(int i=0;i<2;++i)
  {
   float ec=i?5.3:3.6; float2 q=p*ec+i*17.3, ce=floor(q); float3 r=frac(sin(dot(ce,float2(127.1,311.7))+float3(0,1.7,4.1))*43758.5453); float an=r.x*6.2832; float2 o=frac(q)-0.5-(r.yz-0.5)*0.52;
   o=float2(o.x*cos(an)-o.y*sin(an),o.x*sin(an)+o.y*cos(an)); float la=max(0.03,lu*ec), v=(1-smoothstep(0.15,0.15+la,length(float2(o.x,o.y*(1.7+o.x*2.4)))))*step(frac(r.x*57.3+r.y*13.7),dens);
   v=lerp(v,dens*0.06,saturate(la*2.4-0.6)); pet=lerp(pet,lerp(PETALE,ORANGE*1.25,step(0.7,r.z))*(0.75+0.55*r.y),step(petale,v)*step(0.01,v)); petale=max(petale,v);
  }
 }
 float fin=3.34+0.30*(b2.g-0.5)+0.26*(k1.b-0.5)+0.10*(t2.b-0.7); fin=lerp(fin,3.78,vib);
 float mr=1-smoothstep(fin,fin+0.05+lu,a);
 c=lerp(c,b*(1-0.35*(1-smoothstep(0.0,0.10,fin-a))*(1-vib)),mr); c=lerp(c,pet,petale*0.95);
 G=lerp(G,float3((g1.rg*2-1)*1.05*(1-0.45*peint)*(1-joint)*(1-0.6*sab)*pres+(g2.rg*2-1)*0.30,0),mr); O=lerp(O,saturate(0.35+g1.b*0.85),mr);
 Rug=lerp(Rug,lerp(lerp(0.78,0.64,roues*0.6+0.2*g2.a),0.62,joint),mr); Spe=lerp(Spe,lerp(0.13,0.10,joint),mr); Emi*=1-mr;
 // Mirage de chaleur, loin devant
 float ras=dot(Cv,N), mir=(1-smoothstep(0.016,0.046,ras))*smoothstep(40,80,z)*(1-smoothstep(180,320,z));
 mir*=smoothstep(0.40,0.58,Bru.SampleLevel(BruSampler,float2(s*0.011+T*0.02,u*0.05+T*0.04),0).r*0.6+Bru.SampleLevel(BruSampler,float2(s*0.03-T*0.13,u*0.08),0).b*0.4)*mr;
 c*=1-0.85*mir; Emi+=float3(0.46,0.70,0.68)*0.75*mir; Rug=lerp(Rug,0.3,mir); G*=1-mir;
}
#undef LIS
G-=N*dot(G,N); Nor=normalize(N-G); Occ=saturate(O); Emi+=c*Occ*REB(N);
return c;'''

# ------------------------------------------------------------------ Mer
MER = '''
float2 p=P.xy*0.01, dx=ddx(p), dy=ddy(p); float d=UV.x, plage=UV.y, z=Z*0.01;
#define LIS(t,k,o) t.SampleGrad(MeSampler,p*(k)+(o),dx*(k),dy*(k))
#define TR(v) float2((v).x*0.8-(v).y*0.6,(v).x*0.6+(v).y*0.8)
#define RT(v) float2((v).x*0.8+(v).y*0.6,(v).y*0.8-(v).x*0.6)
#define TOU(t,k,o) t.SampleGrad(MeSampler,TR(p)*(k)+(o),TR(dx)*(k),TR(dy)*(k))
float4 b1=LIS(Bru,0.0030,0.0), b2=LIS(Bru,0.017,0.4);
float n1=b1.r, n2=b2.r;
float recif=215+90*(n1-0.5), calme=1-smoothstep(recif-60,recif+20,d);
float4 m1=LIS(Me,0.023,float2(0.007,0.012)*T), m2=TOU(Me,0.071,float2(-0.019,0.026)*T), m3=LIS(Me,0.23,float2(0.060,-0.047)*T), m4=TOU(Me,0.0063,float2(0.0018,0.0034)*T);
float2 g=(m1.rg*2-1)*lerp(0.42,0.17,calme)+RT(m2.rg*2-1)*lerp(0.36,0.24,calme)+(m3.rg*2-1)*0.20+RT(m4.rg*2-1)*lerp(0.34,0.10,calme);
float dd=d+(n2-0.5)*34+g.x*16;
// Le fond se voit a travers l'eau : sable, puis lagon, corail, et le bleu du large
float3 c=lerp(SABLE*0.62,lerp(TURQUOISE,EAUCLAIRE*0.92,plage),smoothstep(-1.0,4.5,d+g.y*3));
c=lerp(c,LAGON*0.88,smoothstep(2,17,dd));
c=lerp(c,TURQUOISE*0.80,smoothstep(24,95,dd));
float corail=smoothstep(0.54,0.66,b2.b*0.6+b2.g*0.4+g.x*0.25)*smoothstep(30,64,d)*(1-smoothstep(recif-24,recif,d));
c=lerp(c,PETROLE*0.55,corail*0.70);
c=lerp(c,PETROLE*0.72,smoothstep(recif-8,recif+50,dd));
c=lerp(c,PROFOND*0.62,smoothstep(recif+40,recif+230,dd));
// Lumiere qui danse sur le fond
float ca=min(LIS(Me,0.105,float2(0.013,0.018)*T).a,TOU(Me,0.082,float2(-0.016,0.012)*T).a);
c*=1+(smoothstep(0.30,0.85,ca)*1.5-0.22)*(1-smoothstep(4,60,d))*smoothstep(0.10,0.55,Cv.z)*smoothstep(0.5,4,d);
// Ecume : ou elle nait (rivage, recif, rochers), et la dentelle qui la dessine
float passe=smoothstep(0.34,0.52,b1.g), n3=b2.g, n4=m2.b*0.4+b2.b*0.6;
float ec=exp(-pow((d-recif-5*sin(T*0.45+n2*12))/9,2))*passe*smoothstep(0.30,0.60,n3*0.55+n4*0.5)*1.05;
ec=max(ec,exp(-pow((d-recif-28+8*sin(T*0.3+n1*20))/7,2))*passe*0.75*smoothstep(0.42,0.68,n4));
float ph=frac(d/19+T*0.085+n2*0.9);
ec=max(ec,exp(-ph*9)*(1-smoothstep(9,40,d))*smoothstep(0.30,0.55,b2.b)*plage*0.85);
ec=max(ec,(1-smoothstep(0.3,2.6+1.8*sin(T*0.7+n2*14),d))*0.95);
ec=max(ec,(1-plage)*(1-smoothstep(1.5,9+4*sin(T*0.9+n2*20),d))*0.85);
ec=max(ec,(1-calme)*smoothstep(0.66,0.80,m4.a*0.35+b2.b*0.75)*0.42);
ec=saturate(ec)*(1-smoothstep(500,1100,d));
float dent=max(LIS(Me,0.058,g*0.06+float2(0.004,0.006)*T).b,m3.b*0.7);
float mou=smoothstep(1.02-ec,1.32-ec,dent*0.80+0.22);
c=lerp(c,float3(0.86,0.90,0.88),mou*0.94);
g*=lerp(1,0.55,mou);
Nor=normalize(float3(-g,1));
Rug=1; Spe=0;
#undef LIS
#undef TOU
#undef TR
#undef RT
Emi=c*lerp(0.42,0.12,mou);
{
 // Vu de loin, on ne voit que la face des vagues tournee vers nous : elle reflete le ciel plus haut que l'horizon.
 float3 S=normalize(float3(-0.80,-0.42,0.50)), nr=normalize(float3(-g*lerp(0.8,0.35,saturate(z/260)),1)), rv=reflect(-Cv,nr);
 rv.z=abs(rv.z)+lerp(0.03,0.16,saturate(z/500)); rv=normalize(rv); float h=rv.z, a=acos(clamp(dot(rv,S),-1,1)), fr=0.02+0.40*pow(1-saturate(dot(Cv,nr)),4.2);
 float3 eau=c; { VOUTE float az=atan2(rv.y,rv.x)*0.15915494+g.x*0.012, fl=lerp(3.0,5.6,saturate(z/220)); /* les vagues etirent et fondent le reflet des nuages */ float4 n=(Nua.SampleLevel(NuaSampler,float2(az,1-sqrt(h)),fl)+Nua.SampleLevel(NuaSampler,float2(az+0.006,1-sqrt(saturate(h+0.09))),fl)+Nua.SampleLevel(NuaSampler,float2(az-0.007,1-sqrt(saturate(h+0.22))),fl))/3; c=lerp(c,float3(1.0,0.84,0.64)*2.75*(n.r*n.r*2.6)*0.62+float3(0.27,0.43,0.52)*n.g*0.80,n.a*0.8); eau=c; }
 float3 re=eau*fr+float3(1.0,0.74,0.42)*(pow(saturate(dot(rv,S)),700)*26+pow(saturate(dot(rv,S)),48)*0.55)*(0.25+fr*2);
 Emi=lerp(Emi*(1-fr*0.6)+re,Emi,mou);
}
return c*lerp(0.62,0.95,mou);'''.replace('VOUTE', VOUTE)

VENT = '''float2 q=P.xy; float r=sin(T*3.7+q.x*0.013+q.y*0.011+P.z*0.01)*0.35, w=sin(T*1.1+q.x*0.0012+q.y*0.0017);
return float3(w*0.7+0.45+r,cos(T*0.83+q.x*0.0015)*0.5+r*0.6,r*0.5-abs(w)*0.15)*A.x;'''
DECODE = 'float3 c=V; c=c*(c*(c*0.305306011+0.682171111)+0.012522878);\n'


class Mat:
    def __init__(self, nom, **props):
        path = f'{DIR}/{nom}'
        if EAL.does_asset_exist(path):
            EAL.delete_asset(path)
        self.m = unreal.AssetToolsHelpers.get_asset_tools().create_asset(nom, DIR, unreal.Material, unreal.MaterialFactoryNew())
        self.path = path
        for k, v in props.items():
            self.m.set_editor_property(k, v)

    def node(self, cls, **props):
        e = MEL.create_material_expression(self.m, getattr(unreal, 'MaterialExpression' + cls), -900, 0)
        for k, v in props.items():
            e.set_editor_property(k, v)
        return e

    def pos(self, fixe=False):
        t = unreal.WorldPositionIncludedOffsets
        return self.node('WorldPosition', world_position_shader_offset=t.WPT_EXCLUDE_ALL_SHADER_OFFSETS if fixe else t.WPT_DEFAULT)

    def uv(self, k):
        return self.node('TextureCoordinate', coordinate_index=k)

    def img(self, nom):
        x, t = IMAGES['T_' + nom]
        return self.node('TextureObject', texture=x, sampler_type=t)

    def rgba(self):
        vc, r = self.node('VertexColor'), self.node('AppendVector')
        MEL.connect_material_expressions(vc, '', r, 'A')
        MEL.connect_material_expressions(vc, 'A', r, 'B')
        return r

    def custom(self, code, sortie, entrees, plus=()):
        for k in sorted(COUL, key=len, reverse=True):
            code = code.replace(k, COUL[k])
        e = self.node('Custom', code=code, output_type=sortie)
        liste = []
        for nom in entrees:
            i = unreal.CustomInput()
            i.set_editor_property('input_name', nom)
            liste.append(i)
        e.set_editor_property('inputs', liste)
        if plus:
            liste = []
            for nom, t in plus:
                o = unreal.CustomOutput()
                o.set_editor_property('output_name', nom)
                o.set_editor_property('output_type', t)
                liste.append(o)
            e.set_editor_property('additional_outputs', liste)
        for nom, src in entrees.items():
            src, out = src if isinstance(src, tuple) else (src, '')
            if not MEL.connect_material_expressions(src, out, e, nom):
                raise RuntimeError(f'{self.path} : entree {nom} non reliee')
        return e

    def relie(self, e, out, prop):
        if not MEL.connect_material_property(e, out, prop):
            raise RuntimeError(f'{self.path} : {prop} non relie')

    def sorties(self, e, **quoi):
        for out, prop in quoi.items():
            self.relie(e, out, prop)

    def fini(self):
        err = MEL.recompile_material(self.m)
        EAL.save_asset(self.path)
        unreal.log(f'MSF materiau {self.path} : {list(err) if err else "ok"}')


def sol():
    m = Mat('M_Sol', tangent_space_normal=False)
    e = m.custom(SOL, F3, dict(P=m.pos(), V=m.rgba(), Nw=m.node('VertexNormalWS'), UV=m.uv(0), K=m.uv(1), T=m.node('Time'), Cv=m.node('CameraVectorWS'), Z=m.node('PixelDepth'),
                               Bru=m.img('Bruits'), Her=m.img('Herbe'), Ter=m.img('Terre'), Roc=m.img('Roche'), Can=m.img('Canopee'), Sab=m.img('Sable'), Tra=m.img('Traces'), Lav=m.img('Lave'), Bit=m.img('Bitume')),
                 [('Rug', F1), ('Spe', F1), ('Occ', F1), ('Nor', F3), ('Emi', F3)])
    m.relie(e, '', MP.MP_BASE_COLOR)
    m.sorties(e, Rug=MP.MP_ROUGHNESS, Spe=MP.MP_SPECULAR, Occ=MP.MP_AMBIENT_OCCLUSION, Nor=MP.MP_NORMAL, Emi=MP.MP_EMISSIVE_COLOR)
    m.fini()


def mer():
    m = Mat('M_Mer', tangent_space_normal=False)
    t, uv = m.node('Time'), m.uv(0)
    e = m.custom(MER, F3, dict(P=m.pos(), UV=uv, T=t, Z=m.node('PixelDepth'), Cv=m.node('CameraVectorWS'), Me=m.img('Mer'), Bru=m.img('Bruits'), Nua=m.img('Nuages')), [('Rug', F1), ('Spe', F1), ('Nor', F3), ('Emi', F3)])
    m.relie(e, '', MP.MP_BASE_COLOR)
    m.sorties(e, Rug=MP.MP_ROUGHNESS, Spe=MP.MP_SPECULAR, Nor=MP.MP_NORMAL, Emi=MP.MP_EMISSIVE_COLOR)
    e = m.custom('''float2 p=P.xy*0.01; float d=UV.x;
float A=(2+9*saturate(d/50)+26*smoothstep(190,330,d))*(1-smoothstep(2200,4000,length(p)));
return float3(0,0,A*(sin(dot(p,float2(0.051,0.033))+T*0.9)*0.6+sin(dot(p,float2(-0.037,0.071))+T*1.25)*0.4));''',
                 F3, dict(P=m.pos(True), UV=uv, T=t))
    m.relie(e, '', MP.MP_WORLD_POSITION_OFFSET)
    m.fini()


# Une matiere fine posee sur un objet : 1 bois, 2 toile, 3 ecorce, 4 crepi, 5 tole, 6 paille, 7 pierre. Pose sur trois axes.
GRAIN = '''float3 N=normalize(Nw)*Ts, An=abs(N), G=0, Dx=ddx(W), Dy=ddy(W); float k=B.x, O=1, cl=1;
float2 q=An.z>max(An.x,An.y)?W.xy:(An.x>An.y?W.yz:W.xz), qx=An.z>max(An.x,An.y)?Dx.xy:(An.x>An.y?Dx.yz:Dx.xz), qy=An.z>max(An.x,An.y)?Dy.xy:(An.x>An.y?Dy.yz:Dy.xz);
float2 e=0;
[branch] if(k>0.5)
{
 q*=0.01; qx*=0.01; qy*=0.01; float4 t=float4(0.5,0.5,0.75,0.5); bool couche=k>10.5, stipe=k>11.5; if(couche) { k=stipe?3:1; q=q.yx; qx=qx.yx; qy=qy.yx; } float2 ec=1; float pe=1, f=1;
 [branch] if(k<1.5) { ec=float2(1.6,0.8); t=Boi.SampleGrad(BruSampler,q*ec,qx*ec,qy*ec); pe=1.1; f=1.0; }
 else if(k<2.5) { ec=float2(5,5); t=Toi.SampleGrad(BruSampler,q*ec,qx*ec,qy*ec); pe=0.45; f=0.7; }
 else if(k<3.5) { ec=stipe?float2(0.72,0.42):float2(1.1,0.75); t=Eco.SampleGrad(BruSampler,q*ec,qx*ec,qy*ec); pe=1.7; f=1.1; }
 else if(k<4.5) { ec=float2(0.55,0.55); t=Ter.SampleGrad(BruSampler,q*ec,qx*ec,qy*ec); float4 s=Bru.SampleGrad(BruSampler,q*float2(0.31,0.07),qx*float2(0.31,0.07),qy*float2(0.31,0.07)); pe=0.30; f=0.35; cl=0.82+0.36*s.r-0.22*smoothstep(0.62,0.8,s.g); }
 else if(k<5.5) { ec=float2(0.4,0.4); t=Bru.SampleGrad(BruSampler,q*ec,qx*ec,qy*ec); float r=smoothstep(0.62,0.80,t.g*0.6+t.b*0.4); c=lerp(c,float3(0.16,0.055,0.02),r*0.6); Rg=lerp(Rg,0.9,r); t=float4(0.5,0.5,0.75,0.35+0.3*t.r); f=0.6; }
 else if(k<6.5) { ec=float2(4.2,0.55); t=Boi.SampleGrad(BruSampler,q*ec,qx*ec,qy*ec); pe=2.6; f=1.7; }
 else { ec=float2(0.30,0.30); t=Roc.SampleGrad(BruSampler,q*ec,qx*ec,qy*ec); pe=1.7; f=1.0; }
 e=(t.rg*2-1)*pe; if(couche) e=e.yx; O=lerp(1,saturate(t.b*1.3),0.8); cl*=max(0.05,lerp(1,t.a*2,f));
}
else { float4 t=Bru.SampleGrad(BruSampler,q*0.006,qx*0.006,qy*0.006); cl=0.93+0.14*t.r; }
c*=cl; G=An.z>max(An.x,An.y)?float3(e,0):(An.x>An.y?float3(0,e):float3(e.x,0,e.y));
G-=N*dot(G,N);
'''


def grain(m, fixe):
    # Les objets qui bougent emportent leur matiere : on la pose dans leur propre repere.
    W = m.pos(True) if fixe else m.node('LocalPosition', included_offsets=unreal.PositionIncludedOffsets.EXCLUDE_OFFSETS)
    return dict(W=W, B=m.uv(1), Nw=m.node('VertexNormalWS'), Ts=m.node('TwoSidedSign'), Bru=m.img('Bruits'), Boi=m.img('Bois'), Toi=m.img('Toile'), Eco=m.img('Ecorce'), Ter=m.img('Terre'), Roc=m.img('Roche'))


def vegetal():
    m = Mat('M_Vegetal', shading_model=SM.MSM_TWO_SIDED_FOLIAGE, two_sided=True, used_with_instanced_static_meshes=True, tangent_space_normal=False)
    vc, uv, t = m.node('VertexColor'), m.uv(0), m.node('Time')
    e = m.custom(REB + DECODE + '''Rg=A; c*=0.80+0.38*R; c=lerp(c,c*float3(1.30,1.05,0.55),frac(R*7.31)*0.5*step(0.001,UV.y));
''' + GRAIN + '''Occ=O; Nor=normalize(N-G); Sss=c*UV.y*0.85; Emi=c*O*REB(N); return c;''',
                 F3, dict(V=vc, A=(vc, 'A'), UV=uv, R=m.node('PerInstanceRandom'), **grain(m, True)), [('Rg', F1), ('Occ', F1), ('Nor', F3), ('Sss', F3), ('Emi', F3)])
    m.relie(e, '', MP.MP_BASE_COLOR)
    m.sorties(e, Rg=MP.MP_ROUGHNESS, Occ=MP.MP_AMBIENT_OCCLUSION, Nor=MP.MP_NORMAL, Sss=MP.MP_SUBSURFACE_COLOR, Emi=MP.MP_EMISSIVE_COLOR)
    m.relie(m.node('Constant', r=0.09), '', MP.MP_SPECULAR)
    m.relie(m.custom(VENT, F3, dict(P=m.pos(True), T=t, A=uv)), '', MP.MP_WORLD_POSITION_OFFSET)
    m.fini()


def feuilles():
    # Feuillage decoupe dans la planche : la normale vient du sommet (forme de la couronne) et de chaque feuille
    m = Mat('M_Feuilles', shading_model=SM.MSM_TWO_SIDED_FOLIAGE, blend_mode=BM.BLEND_MASKED, two_sided=True, used_with_instanced_static_meshes=True, tangent_space_normal=False, opacity_mask_clip_value=0.42)
    vc, uv, t = m.node('VertexColor'), m.uv(0), m.node('Time')
    e = m.custom(REB + DECODE + '''float4 f=Fe.Sample(FeSampler,B.xy), n=Fn.Sample(FeSampler,B.xy);
float3 k=f.rgb*c*2; k*=0.80+0.40*R; k=lerp(k,k*float3(1.25,1.06,0.62),frac(R*7.31)*0.45);
float3x3 M=Parameters.TangentToWorld; float2 s=(n.rg*2-1)*0.85;
Nor=normalize(M[2]+s.x*M[0]+s.y*M[1]); Msk=f.a; Occ=A*n.b; Rug=lerp(0.62,0.42,n.b);
Sss=k*float3(1.25,1.12,0.55)*n.a*UV.y*A; Emi=k*n.b*A*REB(Nor); return k*lerp(0.5,1,n.b*A);''',
                 F3, dict(V=vc, A=(vc, 'A'), UV=uv, B=m.uv(1), R=m.node('PerInstanceRandom'), Fe=m.img('Feuilles'), Fn=m.img('FeuillesN')), [('Msk', F1), ('Rug', F1), ('Occ', F1), ('Nor', F3), ('Sss', F3), ('Emi', F3)])
    m.relie(e, '', MP.MP_BASE_COLOR)
    m.sorties(e, Msk=MP.MP_OPACITY_MASK, Rug=MP.MP_ROUGHNESS, Occ=MP.MP_AMBIENT_OCCLUSION, Nor=MP.MP_NORMAL, Sss=MP.MP_SUBSURFACE_COLOR, Emi=MP.MP_EMISSIVE_COLOR)
    m.relie(m.node('Constant', r=0.07), '', MP.MP_SPECULAR)
    m.relie(m.custom(VENT, F3, dict(P=m.pos(True), T=t, A=uv)), '', MP.MP_WORLD_POSITION_OFFSET)
    m.fini()


def objets():
    m = Mat('M_Objets', two_sided=True, used_with_instanced_static_meshes=True, tangent_space_normal=False)
    vc, uv, t = m.node('VertexColor'), m.uv(0), m.node('Time')
    g = grain(m, False)
    loc = m.node('Transform', transform_source_type=unreal.MaterialVectorCoordTransformSource.TRANSFORMSOURCE_WORLD, transform_type=unreal.MaterialVectorCoordTransform.TRANSFORM_LOCAL)
    if not MEL.connect_material_expressions(g['Nw'], '', loc, ''):
        raise RuntimeError('normale locale non reliee')
    g['Nw'] = loc
    e = m.custom(REB + DECODE + 'Rg=A;\n' + GRAIN + '''Occ=O; Nor=normalize(TransformLocalVectorToWorld(Parameters,N-G)); Emi=c*UV.y+c*O*REB(Nor); return c;''',
                 F3, dict(V=vc, A=(vc, 'A'), UV=uv, **g), [('Rg', F1), ('Occ', F1), ('Nor', F3), ('Emi', F3)])
    m.relie(e, '', MP.MP_BASE_COLOR)
    m.sorties(e, Rg=MP.MP_ROUGHNESS, Occ=MP.MP_AMBIENT_OCCLUSION, Nor=MP.MP_NORMAL, Emi=MP.MP_EMISSIVE_COLOR)
    m.relie(m.node('Constant', r=0.22), '', MP.MP_SPECULAR)
    m.relie(m.custom(VENT, F3, dict(P=m.pos(True), T=t, A=uv)), '', MP.MP_WORLD_POSITION_OFFSET)
    m.fini()


def corps():
    # Habitants et cyclistes. 8 peau, 9 tissu, 10 cheveux : le grain suit le membre (UV0, carreaux de 8 cm). En dessous de 8 : leurs accessoires.
    m = Mat('M_Corps', shading_model=SM.MSM_SUBSURFACE, two_sided=True, tangent_space_normal=False)
    vc, uv = m.node('VertexColor'), m.uv(0)
    g = grain(m, False)
    loc = m.node('Transform', transform_source_type=unreal.MaterialVectorCoordTransformSource.TRANSFORMSOURCE_WORLD, transform_type=unreal.MaterialVectorCoordTransform.TRANSFORM_LOCAL)
    vue = m.node('Transform', transform_source_type=unreal.MaterialVectorCoordTransformSource.TRANSFORMSOURCE_WORLD, transform_type=unreal.MaterialVectorCoordTransform.TRANSFORM_LOCAL)
    if not MEL.connect_material_expressions(g['Nw'], '', loc, '') or not MEL.connect_material_expressions(m.node('CameraVectorWS'), '', vue, ''):
        raise RuntimeError('repere local non relie')
    g['Nw'] = loc
    e = m.custom(REB + DECODE + '''Rg=A; Sss=0; Emi=0; Spe=0.35;
[branch] if(B.x>7.5&&B.x<10.5)
{
 float3 N=normalize(Nw)*Ts, Dx=ddx(W), Dy=ddy(W); float2 gx=ddx(UV), gy=ddy(UV);
 // Repere du membre : U en fait le tour, V suit sa longueur
 float3 py=cross(Dy,N), px=cross(N,Dx), Tu=py*gx.x+px*gy.x, Tv=py*gx.y+px*gy.y; float k=rsqrt(max(1e-12,max(dot(Tu,Tu),dot(Tv,Tv)))); Tu*=k; Tv*=k;
 float2 s=0, v2=UV*float2(1,0.37)+float2(0,0.31), x2=gx*float2(1,0.37), y2=gy*float2(1,0.37); float O=1, ras=1-saturate(dot(N,Vl));
 [branch] if(B.x<8.5)
 {
  float4 t=Pe.SampleGrad(BruSampler,UV,gx,gy), l=Pe.SampleGrad(BruSampler,v2,x2,y2);
  float vie=t.a*0.5+l.a*0.5; s=(t.rg*2-1)*0.42+(l.rg*2-1)*0.25;
  c*=lerp(1,vie*2,0.55); c=lerp(c,c*float3(1.10,0.86,0.80),saturate((l.a-0.5)*3.2)); O=lerp(1,saturate(t.b*1.35),0.45);
  // Peau au soleil : un peu de sueur sur les reliefs, un duvet clair en lumiere rasante
  Rg=lerp(0.60,0.40,smoothstep(0.44,0.62,l.a+(t.b-0.72)*0.25)); Spe=0.24; c*=1+0.16*ras*ras*ras; Sss=c*float3(0.34,0.15,0.09);
 }
 else if(B.x<9.5)
 {
  float4 t=Je.SampleGrad(BruSampler,UV,gx,gy), l=Je.SampleGrad(BruSampler,v2,x2,y2);
  s=(t.rg*2-1)*0.40+(l.rg*2-1)*float2(0.26,0.36); c*=lerp(1,t.a*2,0.7)*lerp(1,l.a*2,0.18); O=lerp(1,saturate(l.b*t.b*1.9),0.35);
  Rg=lerp(A,0.72,0.5); Spe=0.10; c*=1+0.38*ras*ras*ras; Sss=c*0.06;
 }
 else
 {
  float2 h1=float2(2,0.55), h2=float2(3,0.31); float4 t=Ch.SampleGrad(BruSampler,UV*h1,gx*h1,gy*h1), l=Ch.SampleGrad(BruSampler,UV*h2+0.4,gx*h2,gy*h2);
  s=(t.rg*2-1)*float2(0.95,0.35)+(l.rg*2-1)*float2(0.6,0.2); c*=lerp(1,t.a*2,0.9)*lerp(1,l.a*2,0.5); O=lerp(1,saturate(t.b*1.3),0.7); Rg=0.44; Spe=0.36; Sss=c*0.25;
 }
 Occ=O; Nor=normalize(TransformLocalVectorToWorld(Parameters,normalize(N-s.x*Tu-s.y*Tv))); Emi=c*O*REB(Nor)*(B.x<8.5?float3(0.98,1.22,1.36):1.4); /* un peu plus de clarte sur les gens a l ombre : on doit lire les visages */ return c;
}
''' + GRAIN + '''Occ=O; Nor=normalize(TransformLocalVectorToWorld(Parameters,N-G)); Emi=c*UV.y+c*O*REB(Nor); return c;''',
                 F3, dict(V=vc, A=(vc, 'A'), UV=uv, Vl=vue, Pe=m.img('Peau'), Je=m.img('Jersey'), Ch=m.img('Cheveux'), **g), [('Rg', F1), ('Occ', F1), ('Nor', F3), ('Emi', F3), ('Sss', F3), ('Spe', F1)])
    m.relie(e, '', MP.MP_BASE_COLOR)
    m.sorties(e, Rg=MP.MP_ROUGHNESS, Occ=MP.MP_AMBIENT_OCCLUSION, Nor=MP.MP_NORMAL, Emi=MP.MP_EMISSIVE_COLOR, Sss=MP.MP_SUBSURFACE_COLOR, Spe=MP.MP_SPECULAR)
    m.relie(m.node('Constant', r=0.55), '', MP.MP_OPACITY)
    # Le geste : chaque sommet sait ou il va dans la pose suivante (cm) ; le jeu dit a chaque image ou en est la personne.
    k = m.node('ScalarParameter', parameter_name='Chemin', default_value=0.0, use_custom_primitive_data=True, primitive_data_index=0)
    m.relie(m.custom('return TransformLocalVectorToWorld(Parameters,float3(B.y,D)*K);', F3, dict(B=m.uv(1), D=m.uv(2), K=k)), '', MP.MP_WORLD_POSITION_OFFSET)
    m.fini()


def lave():
    m = Mat('M_Lave', shading_model=SM.MSM_UNLIT)
    e = m.custom('''float2 p=P.xy*0.01, dx=ddx(p), dy=ddy(p);
float4 b=Bru.SampleGrad(BruSampler,p*0.013+float2(T*0.0021,0),dx*0.013,dy*0.013), l=Lav.SampleGrad(BruSampler,p*0.045+(b.rg-0.5)*0.22+float2(T*0.0035,T*0.0022),dx*0.045,dy*0.045);
float f=saturate(1.25-l.b*1.55), ch=smoothstep(0.42,0.66,b.g*0.6+b.b*0.4+sin(T*0.25+b.r*18)*0.05);
float3 e=lerp(float3(0.045,0.012,0.008)*(l.a*2),float3(1.6,0.12,0.008),smoothstep(0.15,0.5,f+ch*0.25)); e=lerp(e,float3(7,1.5,0.14),smoothstep(0.45,0.85,f*0.7+ch*0.55)); return lerp(e,float3(13,6,1.3),smoothstep(0.85,1.15,f*0.6+ch*0.75));''',
                 F3, dict(P=m.pos(), T=m.node('Time'), Bru=m.img('Bruits'), Lav=m.img('Lave')))
    m.relie(e, '', MP.MP_EMISSIVE_COLOR)
    m.fini()


def fumee():
    # Panache : des volumes aux bords fondus, eclaires par le soleil et rougis par le cratere
    m = Mat('M_Fumee', shading_model=SM.MSM_UNLIT, blend_mode=BM.BLEND_TRANSLUCENT)
    e = m.custom('''float3 N=normalize(Nw), S=normalize(float3(-0.80,-0.42,0.50)); float f=saturate(dot(N,Cv)), z=P.z*0.01; float2 q=float2(dot(P.xy,normalize(float2(Cv.y,-Cv.x)))*0.01,z);
float4 a=Bru.Sample(BruSampler,q*0.0045+float2(T*0.004,-T*0.006)), b=Bru.Sample(BruSampler,q*0.017+float2(-T*0.008,-T*0.012));
float d=a.r*0.45+b.r*0.30+b.b*0.25; Opa=smoothstep(0.02,0.75,f)*smoothstep(0.34,0.62,d+f*0.22)*saturate((z-285)/60)*0.62;
float l=saturate(dot(N,S)*0.45+0.5+(d-0.5)*0.9); float3 c=lerp(float3(0.20,0.21,0.23),float3(1.0,0.80,0.62)*1.02,l); return c+float3(1.6,0.32,0.05)*exp(-(z-300)/55)*(1-l*0.5);''',
                 F3, dict(P=m.pos(), Nw=m.node('VertexNormalWS'), Cv=m.node('CameraVectorWS'), T=m.node('Time'), Bru=m.img('Bruits')), [('Opa', F1)])
    m.relie(e, '', MP.MP_EMISSIVE_COLOR)
    m.relie(e, 'Opa', MP.MP_OPACITY)
    m.fini()


def ciel():
    # Bleu-vert profond au zenith, brume claire puis peche a l'horizon ; nuages calcules ; un halo d'affiche autour du soleil
    m = Mat('M_Ciel', shading_model=SM.MSM_UNLIT, two_sided=True, is_sky=True)
    e = m.custom('''float3 d=normalize(P-C), S=normalize(float3(-0.80,-0.42,0.50)); float h=saturate(d.z), a=acos(clamp(dot(d,S),-1,1));
VOUTE
float r=a/0.062, w=0.05;
c=lerp(c,MOUTARDE*1.75,0.20*(1-smoothstep(1.55,1.55+w,r))); c=lerp(c,ORANGE*2.3,0.15*smoothstep(1.55,1.55+w,r)*(1-smoothstep(2.15,2.15+w,r))); c=lerp(c,TERRA*1.35,0.12*smoothstep(2.15,2.15+w,r)*(1-smoothstep(2.85,2.85+w,r)));
float2 q=d.xy/(d.z+0.16), ro=float2(dot(q,float2(0.86,0.50)),dot(q,float2(-0.50,0.86)));
float ci=Bru.SampleLevel(BruSampler,ro*float2(0.030,0.115)+T*0.0003,0).r*0.55+Bru.SampleLevel(BruSampler,ro*float2(0.085,0.36)+T*0.0005,0).g*0.30+Bru.SampleLevel(BruSampler,ro*float2(0.27,0.75),0).b*0.15;
c=lerp(c,float3(0.93,0.90,0.84)*(0.90+0.8*exp(-a*2.4)),smoothstep(0.50,0.74,ci)*smoothstep(0.08,0.40,h)*0.40);
c+=float3(1.0,0.84,0.58)*exp(-max(0,a-0.0135)*230)*24*(1-View.RenderingReflectionCaptureMask);
float2 uv=float2(atan2(d.y,d.x)*0.15915494,1-sqrt(h)); uv+=(Bru.SampleLevel(BruSampler,uv*float2(6,3)+T*0.0009,0).rg-0.5)*float2(0.0016,0.0030);
float4 n=Nua.SampleLevel(NuaSampler,uv,0);
float3 k=float3(1.0,0.84,0.64)*2.75*(n.r*n.r*2.6)*0.62+float3(0.27,0.43,0.52)*n.g*0.80+float3(0.30,0.20,0.10)*(1-n.g)*0.35;
k=lerp(k,c,n.b); c=lerp(c,k,n.a);
return c*F;'''.replace('VOUTE', VOUTE), F3, dict(P=m.pos(), C=m.node('CameraPositionWS'), T=m.node('Time'), Bru=m.img('Bruits'), Nua=m.img('Nuages'), F=m.node('ScalarParameter', parameter_name='Force', default_value=1.0)))
    m.relie(e, '', MP.MP_EMISSIVE_COLOR)
    m.fini()


for f in (sol, mer, vegetal, feuilles, objets, corps, lave, fumee, ciel):
    if not SEULS or f.__name__ in SEULS:
        f()
unreal.log('MSF materiaux termines')
