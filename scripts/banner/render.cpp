// The profile banner in motion. A month of San Francisco water levels in metal columns around the
// JAL cube. Time runs forward one lunar day (24 h 50 min) per loop, the cube rises on the water,
// turns once and settles back. Frame 0 is the still banner, with the
// cube further right to leave room for the name.
//
// Orthographic studio. Units are pixels at the nominal cover size.
// +X right, +Y down the frame, +Z toward the camera.
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <iostream>
#include <random>
#include <string>
#include <vector>
#ifdef _WIN32
#include <fcntl.h>
#include <io.h>
#endif
using namespace std;
struct V {
    float x=0,y=0,z=0;
    float operator[](int i)const{return i==0?x:i==1?y:z;}
    float& operator[](int i){return i==0?x:i==1?y:z;}
    V operator-()const{return {-x,-y,-z};}
    V operator+(V a)const{return {x+a.x,y+a.y,z+a.z};}
    V operator-(V a)const{return {x-a.x,y-a.y,z-a.z};}
    V operator*(V a)const{return {x*a.x,y*a.y,z*a.z};}
    V operator*(float s)const{return {x*s,y*s,z*s};}
    float dot(V a)const{return x*a.x+y*a.y+z*a.z;}
    float len()const{return sqrtf(dot(*this));}
    V unit()const{return (*this)*(1.f/len());}
    V abs()const{return {fabsf(x),fabsf(y),fabsf(z)};}
};
float sq(float a){return a*a;}
float sat(float a){return min(1.f,max(0.f,a));}
float smooth(float a){a=sat(a);return a*a*(3-2*a);}
float curve(float d){return expf(-.5f*d*d);}
float bell(float x,float y){return expf(-.5f*(x*x+y*y));}
V mix(V a,V b,float q){return a+(b-a)*q;}
constexpr V X{1,0,0},Y{0,1,0},Z{0,0,1},white{1,1,1};
constexpr V U{.70710678f,.40824829f,.57735027f},L{-.70710678f,.40824829f,.57735027f},W{0,-.81649658f,.57735027f};
float input[744];
float level(int i,int j){return input[clamp(i,0,30)*24+clamp(j,0,23)];}
float cubic(float a,float b,float c,float d,float x){
    return b+.5f*x*((c-a)+x*((2*a-5*b+4*c-d)+x*(3*b-3*c+d-a)));
}
float tide(float day,float hour){
    int i=floorf(day),j=floorf(hour);
    auto row=[&](int k){
        return cubic(level(k,j-1),level(k,j),level(k,j+1),level(k,j+2),hour-j);
    };
    return cubic(row(i-1),row(i),row(i+1),row(i+2),day-i);
}
// One loop advances the gauge record by a lunar day, after which the tide nearly repeats.
// The small remainder is blended away over the loop, so the last frame meets the first.
constexpr float lunarDay=24.84f;
float phase=0;
float series(float day,float hour){
    auto at=[&](int i,int j){return input[clamp(clamp(i,0,30)*24+j,0,743)];};
    int i=floorf(day),j=floorf(hour);
    auto row=[&](int k){return cubic(at(k,j-1),at(k,j),at(k,j+1),at(k,j+2),hour-j);};
    return cubic(row(i-1),row(i),row(i+1),row(i+2),day-i);
}
float moved(float day,float hour){
    if(phase==0)return 0;
    float ahead=phase*lunarDay,w=smooth(phase);
    return (1-w)*series(day,hour+ahead)+w*series(day,hour+ahead-lunarDay)-series(day,hour);
}
struct Basis {
    V a[3];
    V local(V p)const{return {p.dot(a[0]),p.dot(a[1]),p.dot(a[2])};}
    V screen(V p)const{return a[0]*p.x+a[1]*p.y+a[2]*p.z;}
};
constexpr Basis iso={U,L,W};
constexpr bool finished=true,li=true;
constexpr int mode=1;
int width,height;
float cx,cy,radius,pitch;
constexpr int tex=4096;
unsigned char face[tex*tex];
int at(float x,float y){
    int i=int(tex*(.5f+x)),j=int(tex*(.5f+y));
    return (i<0||j<0||i>=tex||j>=tex)?0:face[i+j*tex];
}
bool active(int id){return id==1||id==6||id==7;}
// A two-pass chamfer metric for the SVG. Only silhouette and enamel
// boundaries contribute to this field. The three face joins stay sharp.
vector<float> enamelMap;
vector<float> findEdges(){
    vector<float> distMap;
    distMap.resize(tex*tex,1e5f);
    for(int y=1;y<tex-1;y++)for(int x=1;x<tex-1;x++){
        int i=x+tex*y;
        auto different=[&](int j){
            return face[i]&&face[j]&&active(face[i])!=active(face[j]);};
        if(different(i+1)||different(i-1)||different(i-tex)||different(i+tex))
            distMap[i]=.5f;
    }
    for(int dir:{1,-1}){
        for(int y=2;y<tex-2;y++)for(int x=2;x<tex-2;x++){
            int i=(dir==1?y:tex-1-y)*tex+(dir==1?x:tex-1-x);
            float* p=&distMap[i];
            int u=dir,v=dir*tex;
            *p=min({*p,min(p[-u],p[-v])+1.f,
                min(p[-v-u],p[-v+u])+1.41421356f,
                min(min(p[-v+2*u],p[-v-2*u]),min(p[-2*v+u],p[-2*v-u]))+2.236068f});
        }
    }
    return distMap;
}
float distanceAt(float x,float y,const vector<float>& distMap){
    x=min(max(x,0.f),tex-2.f);y=min(max(y,0.f),tex-2.f);
    int i=int(x),j=int(y);
    float a=x-i,b=y-j;
    const float* p=&distMap[i+j*tex];
    return (1-b)*(p[0]*(1-a)+p[1]*a)+b*(p[tex]*(1-a)+p[tex+1]*a);
}
struct Box {
    Basis b;
    V o,r;
    float finish,accent,signal;
    int type;
    V delta() const {
        return b.a[0].abs()*r.x+b.a[1].abs()*r.y+b.a[2].abs()*r.z;
    }
    // Ray in local coordinates, returning signed face number.
    float hit(V p,V inv,int& side)const{
        V a=(-r-p)*inv,c=(r-p)*inv;
        float x=min(a.x,c.x),y=min(a.y,c.y),z=min(a.z,c.z);
        float near=max(x,max(y,z)),far=min(max(a.x,c.x),min(max(a.y,c.y),max(a.z,c.z)));
        if(far<max(0.f,near))return 1e6f;
        side=(near==x?0:near==y?1:2);return near;
    }
};
vector<Box> boxes;
struct Bounds {V lo,hi;};
vector<Bounds> bounds;
vector<vector<int>> nearlist;
struct Column {int i,j;float day,hour,rest,ease;};
vector<Column> columns;       // columns[k] drives boxes[k]; 0 is the cube
V seat;                       // where the cube stands at rest
float lift=0,yaw=0;
Basis turned=iso;
float pins[31][24];           // the same record, drilled into the faces of the cube
constexpr int cells=7;
constexpr float relief=75;
void make_scene() {
    seat={cx,cy,0};
    boxes.push_back({iso,seat,{radius,radius,radius},1,0,0,0});
    columns.push_back({});
    mt19937 engine(48),extra(7);
    pitch=2*radius/cells;
    for(int i=-75;i<=75;i++)for(int j=-75;j<=75;j++){
        bool under=max(abs(i),abs(j))<=cells/2;
        if(i+j<-17)continue;
        float day=11+i*.66f,hour=11.9f-j*.47f;
        float v=tide(day,hour);
        // Flatten only the seat of the object. Extend the end readings at the edges.
        float dist=max(abs(i),abs(j))-cells/2.f;
        float ease=smooth((dist-.72f)/5.5f);
        float h=-radius-.44f+((v-1.04f)*relief-10.f)*ease;
        V o=seat+U*(i*pitch)+L*(j*pitch)+W*h;
        // Keep the columns of the still, plus those the tide can lift into view.
        bool still=!under&&!(o.x<-65||o.x>width+65||o.y<-330||o.y>height+45);
        if(!still&&(o.x<-65||o.x>width+65||o.y<-400||o.y>height+150))continue;
        float finish=.85f+.3f*((still?engine():extra())/4294967296.f);
        float half=pitch*.427f;
        boxes.push_back({iso,o-W*134,{half,half,134},finish,0,v,1});
        columns.push_back({i,j,day,hour,v,ease});
    }
    nearlist.resize(boxes.size());
    for(int k=1;k<(int)boxes.size();k++)
        for(int t=1;t<(int)boxes.size();t++)if(t!=k){
            V d=iso.local(boxes[t].o-boxes[k].o).abs()-boxes[k].r-boxes[t].r;
            if(max(d.x,d.y)<pitch*5)nearlist[k].push_back(t);
        }
}
float smoother(float a){a=sat(a);return a*a*a*(a*(a*6-15)+10);}
void pose(float t) {
    phase=t;
    lift=34*smoother((t-.05f)/.25f)*(1-smoother((t-.70f)/.25f));
    yaw=2*3.14159265f*smoother((t-.13f)/.74f);
    if(t<=.13f||t>=.87f)yaw=0;
    float c=cosf(yaw),s=sinf(yaw);
    turned={{U*c+L*s,L*c-U*s,W}};
    boxes[0].o=seat+W*lift;
    boxes[0].b=turned;
    for(int d=0;d<31;d++)for(int h=0;h<24;h++)pins[d][h]=level(d,h)+moved(d,h);
    bounds.resize(boxes.size());
    #pragma omp parallel for
    for(int k=1;k<(int)boxes.size();k++){
        auto& c=columns[k];
        float v=c.rest+moved(c.day,c.hour);
        float h=-radius-.44f+((v-1.04f)*relief-10.f)*c.ease;
        boxes[k].signal=v;
        boxes[k].o=seat+U*(c.i*pitch)+L*(c.j*pitch)+W*(h-134);
        V e=boxes[k].delta();
        bounds[k]={boxes[k].o-e,boxes[k].o+e};
    }
}
V invdir(V d) {return {1/d.x,1/d.y,1/d.z};}
// Integrate an area light and the visible sky over a 2D irradiance cache per face.
struct Patch {
    int nu,nv;
    vector<V> data;
    V sample(float u,float v)const{
        float x=sat(u)*nu,y=sat(v)*nv;
        int i=min(nu-1,int(x)),j=min(nv-1,int(y));
        const V* a=&data[i+j*(nu+1)];
        return mix(mix(a[0],a[1],x-i),mix(a[nu+1],a[nu+2],x-i),y-j);
    }
};
vector<array<Patch,3>> lighting;
float occ(V p,V ray,int k){
    V inv=invdir(iso.local(ray));
    float t=125;
    {
        const Box& f=boxes[0];
        int faceid;
        t=min(t,f.hit(f.b.local(p-f.o),invdir(f.b.local(ray)),faceid));
        if(t<2)return 0;
    }
    for(int j:nearlist[k]){
        const Box& f=boxes[j];
        V loc=iso.local(p-f.o);
        int faceid;
        t=min(t,f.hit(loc,inv,faceid));
        if(t<2)return 0;
    }
    return smooth(t/(mode==1?113:70));
}
void bake(int samples){
    lighting.resize(boxes.size());
    #pragma omp parallel for schedule(dynamic,8)
    for(int k=1;k<(int)boxes.size();k++){
        const Box& f=boxes[k];
        for(int axis=0;axis<3;axis++){
            int a=(axis+1)%3,b=(axis+2)%3;
            V n=f.b.a[axis];
            if(n.z<0)n=-n;
            Patch& l=lighting[k][axis];
            float scale=mode==1?6:13;
            int u=l.nu=min(7,1+int(f.r[a]*2/scale)),v=l.nv=min(7,1+int(f.r[b]*2/scale));
            l.data.resize((u+1)*(v+1));
            for(int j=0;j<=v;j++)for(int i=0;i<=u;i++){
                V p=f.o+n*(f.r[axis]+.035f);
                float x=(2.f*i/u-1),y=(2.f*j/v-1);
                if(a==2)x=1-(1-x)*.074f;
                if(b==2)y=1-(1-y)*.074f;
                p=p+f.b.a[a]*(x*f.r[a])+f.b.a[b]*(y*f.r[b]);
                float ao=0,key=0;
                for(int s=0;s<samples;s++){
                    float r=sqrtf((s+.5f)/samples),t=s*2.3999632f;
                    float dx=r*cosf(t),dy=r*sinf(t);
                    V sun=V{-.75f+.28f*dx,-.88f+.24f*dy,.44f+.48f*dy}.unit();
                    if(n.dot(sun)>0)key+=occ(p,sun,k);
                    if(axis==2 || mode!=1){
                        V sky=n*sqrtf(1-r*r)+f.b.a[a]*dx+f.b.a[b]*dy;
                        ao+=occ(p,sky,k);
                    }
                }
                l.data[j*(u+1)+i]={ao/samples,key/samples,0};
            }
        }
    }
}
V steel{150,185,227},glint{217,234,255},blue{37,130,255},ground{5,7,10};
// Reflections of broad strips and a grazing white card on the chamfer normals.
float strip(V n,V h,float k){return expf(k*min(n.dot(h)-1,0.f));}
// `a`,`b` place the point in the studio light and `id` picks the finish of that side.
// `art` is the same point on the still, which fixes the cut and the register of pins.
V emblem(float a,float b,int id,V art,int side,float clearance,float nx,float ny,float rim,float e){
    float bevel=curve(e/.012f);
    float back=curve((a+.66f*b+.49f)/.62f);
    float fill=bell(a-.92f,(b-.49f)*1.52f);
    V base;
    switch (id){
        case 1: base=V{128,157,193}+V{66,63,57}*back+V{19,22,24}*(-b-.7f); break;
        case 6: base=V{220,231,242}+V{29,23,17}*back+white*(8*(.6f-b));break;
        case 7: base=V{155,179,211}+V{50,52,50}*fill+V{20,17,13}*curve(a/.36f);break;
        case 4: base=V{36,58,94}+V{46,57,69}*back+steel*(.085f*curve((a+b+.55f)/.19f));break;
        case 5: base=V{24,44,76}+V{30,42,60}*fill;break;
        default:base=V{7,13,24}+V{12,19,27}*curve((a+b+.25f)/.24f);
    }
    if(active(id)){
        float incidence=sat(-.59f*nx-.86f*ny+.14f*rim);
        base=base*(1-.20f*rim)+glint*(.43f*incidence+.15f*bevel);
    }else{
        base=base*(1-.62f*rim)+steel*(.2f*sat(ny+.4f*nx)+.26f*bevel);
    }
    if(finished){
        int axis=side==0?2:side==1?1:0;
        V fp{a,b,0};
        fp.z=(1-iso.a[axis].dot(fp))*1.7320508f;
        V local=art;
        float brushed=curve((fp.x+.46f*fp.y-.52f)/.22f);
        base=base*(.94f+.06f*curve((a+.55f*b+.15f)/.6f))+glint*(.035f*brushed);
        if(!active(id))base=base*.75f;
        {
            float seamLight=curve(e/.019f);
            float brush=curve((a+.49f*b+.76f)/.15f);
            float band=curve((a+.49f*b-.36f)/.52f);
            float sky=curve((a-.8f*b-.61f)/.51f);
            float streak=curve((a-.44f*b-.7f)/.044f);
            float kick=curve((a+.7f*b-.58f)/.29f);
            float center=curve((a+.23f*b)/.48f);
            float softbox=bell((a+.36f)/.51f,(b+.62f)/.61f);
            if(active(id)){
                if(id==1){
                    base=base*.77f+glint*(.175f*softbox+.095f*sky+.039f*streak+.07f*center);
                }else if(id==6){
                    base=base*(.76f+.09f*center)+glint*(.15f*brush+.14f*band+.07f*sky+.08f);
                }else{
                    base=base*(.75f+.13f*center)+steel*(.28f*kick+.13f*sky+.04f*streak);
                }
                base=base*(1-.16f*rim)+glint*(.32f*sat(-ny-.51f*nx)+.135f*seamLight);
            }else{
                float amplitude=1.f-smooth(clearance/.031f);
                base=base*(1-.56f*amplitude)+steel*((.18f*kick+.10f*brush+.09f*softbox+.07f*sky)*(1-amplitude));
                base=base+steel*(.24f*sat(ny+.4f*nx)*rim);
                if(id==2||id==3)base=base*.68f;
            }
            if(id==7)base=base*.94f+steel*.034f;
            if(id==6)base=base*.965f+white*7.3f;
            // A pin register, one 31 by 24 table per face. Higher observations
            // open wider dimples in the silver skin and the recessed blue enamel.
            float du=(local[(axis+1)%3]+1)*15.5f;
            float dv=(local[(axis+2)%3]+1)*12;
            int day=clamp(int(du),0,30),hour=clamp(int(dv),0,23);
            float signal=sat((pins[day][hour]+.47f)/2.55f);
            float s=du-day-.5f,t=(dv-hour-.5f)*31.f/24;
            float disk=sqrtf(s*s+t*t);
            float size=active(id)?.085f+.20f*signal:.215f+.193f*signal;
            float dir=(axis==0?s-t:axis==1?t-s:t+s);
            float shine=sat(.5f+dir);
            float rim0=curve((disk-size)/.034f);
            float depression=smooth(.5f+(size-disk)/.064f);
            float density=active(id)?(li?.36f:.50f):.72f;
            float stop=smooth(clearance/.005f);
            base=base*(1-density*depression*stop)+glint*(.135f*shine*rim0*stop);
            float mu=fmodf((local[(axis+2)%3]+1)*radius+256,1.16f);
            base=base+white*(1.05f*cosf(mu*5.417f));
        }
    }
    // Narrow reflection from the edge of a softbox.
    return base+glint*(.10f*rim*curve((b-.51f*a-.13f)/.4f));
}
// The silhouette of the turned cube: a hexagon with the rounded corners of the mark.
struct Outline {
    V n[6];float d[6];V corner[6];
    void build(){
        vector<V> p;
        for(int k=0;k<8;k++)
            p.push_back(turned.screen({k&1?1.f:-1.f,k&2?1.f:-1.f,k&4?1.f:-1.f}));
        // The nearest and farthest corners fall inside. The other six, by angle, are the hull.
        sort(p.begin(),p.end(),[](V a,V b){return a.z<b.z;});
        auto area=[](V a){return a.x*a.x+a.y*a.y;};
        sort(p.begin(),p.end(),[&](V a,V b){return area(a)>area(b);});
        p.resize(6);
        sort(p.begin(),p.end(),[](V a,V b){return atan2f(a.y,a.x)<atan2f(b.y,b.x);});
        for(int k=0;k<6;k++){
            V e=p[(k+1)%6]-p[k];e.z=0;e=e.unit();
            n[k]={e.y,-e.x,0};
            d[k]=n[k].x*p[k].x+n[k].y*p[k].y-round;
        }
        for(int k=0;k<6;k++){
            int q=(k+1)%6;
            float det=n[k].x*n[q].y-n[k].y*n[q].x;
            corner[k]=fabsf(det)<1e-3f?V{p[q].x-n[k].x*round,p[q].y-n[k].y*round,0}:
                V{(d[k]*n[q].y-d[q]*n[k].y)/det,(n[k].x*d[q]-n[q].x*d[k])/det,0};
        }
    }
    static constexpr float round=.239f;
    float signedDistance(float a,float b)const{
        float in=-1e6f,out=1e6f;
        for(int k=0;k<6;k++){
            in=max(in,n[k].x*a+n[k].y*b-d[k]);
            V p=corner[(k+5)%6],e=corner[k]-p,w{a-p.x,b-p.y,0};
            V q=w-e*sat(w.dot(e)/max(1e-9f,e.dot(e)));
            out=min(out,q.len());
        }
        return (in>0?out:in)-round;
    }
} outline;
// One point of the turned cube.
struct Spot {int axis;float s,h;V normal,art,point;bool ok;};
Spot find(float a,float b){
    Spot best{};best.axis=2;
    float top=-1e6f;
    for(int axis=0;axis<3;axis++){
        V n=turned.a[axis];
        float sign=1;
        if(n.z<0){n=-n;sign=-1;}
        if(n.z<1e-3f)continue;
        V p{a,b,(1-n.x*a-n.y*b)/n.z};
        V q=turned.local(p);
        q[axis]=0;
        float over=max(fabsf(q.x),max(fabsf(q.y),fabsf(q.z)));
        // Rounded corners and the pixel next to an edge fall to the nearest side.
        if(-over>top){
            top=-over;
            q.x=min(1.f,max(-1.f,q.x));q.y=min(1.f,max(-1.f,q.y));q.z=min(1.f,max(-1.f,q.z));
            best={axis,axis==1?q.x*sign:-q.y*sign,q.z,n,{},p,over<1.2f};
            best.art=axis==2?V{q.x,q.y,1}:axis==1?V{best.s,1,q.z}:V{1,-best.s,q.z};
        }
    }
    return best;
}
int artId(V art,float& x,float& y){
    V p=iso.screen(art);
    x=p.x;y=p.y;
    // The art has its corners cut round. Step towards the middle of the side to read past them.
    V middle=iso.screen(art.z==1&&fabsf(art.x)<1&&fabsf(art.y)<1?W:art.y==1?L:U);
    for(int k=0;k<12;k++){
        int id=at(x*.303553f,y*.303553f);
        if(id)return id;
        x+=(middle.x-x)*.02f;y+=(middle.y-y)*.02f;
    }
    return 2;
}
float enamel(V art,float& x,float& y,int& id){
    id=artId(art,x,y);
    return distanceAt(x*.303553f*tex+tex*.5f-.5f,y*.303553f*tex+tex*.5f-.5f,enamelMap)/tex;
}
V cube(float a,float b,float silhouette){
    Spot p=find(a,b);
    int id;float x,y;
    float cut=enamel(p.art,x,y,id),edge=-silhouette*.303553f;
    float clearance=min(cut,edge);
    float nx=0,ny=0,rim=0;
    if(clearance<.008f){
        const float w=4.5f/tex/.303553f;
        auto field=[&](float a,float b){
            Spot q=find(a,b);int i;float x,y;
            float c=q.axis==p.axis?enamel(q.art,x,y,i):cut;
            return min(c,max(0.f,-outline.signedDistance(a,b)*.303553f))*tex;
        };
        float dx=field(a-w,b)-field(a+w,b),dy=field(a,b-w)-field(a,b+w);
        rim=1.f-smooth(clearance/.0061f);
        float gain=rim/sqrtf(.00001f+dx*dx+dy*dy);
        nx=gain*dx;ny=gain*dy;
    }
    // Distance on the picture to the edges shared with the other visible sides.
    float e=1;
    for(int axis=0;axis<3;axis++)if(axis!=p.axis){
        V n=turned.a[axis];if(n.z<0)n=-n;
        float away=(1-n.dot(p.point));
        V d{n.y*p.normal.z-n.z*p.normal.y,n.z*p.normal.x-n.x*p.normal.z,0};
        float run=fabsf(away)*p.normal.z/max(1e-3f,d.len());
        e=min(e,run+.1f*(1-smooth(n.z/.3f)));
    }
    bool metal=active(id);
    if(p.axis==2){
        V c=emblem(a,b,id,p.art,0,clearance,nx,ny,rim,e);
        // A lip of metal keeps the outline whole where a cut reaches the far edge.
        return metal?c:mix(c,V{118,142,176},.85f*(1-smooth((edge-.0035f)/.0025f)));
    }
    // A side passes from the light on the left of the studio to the light on the right.
    int side=p.axis==1?1:2;
    float turn=p.normal.x/sqrtf(1-sq(p.normal.dot(W)))/.70710678f;
    float w=smooth(.5f+.5f*turn);
    V l=iso.screen({p.s,1,p.h}),r=iso.screen({1,-p.s,p.h});
    V c=w<1?emblem(l.x,l.y,metal?6:4,p.art,side,clearance,nx,ny,rim,e):V{};
    if(w>0)c=mix(c,emblem(r.x,r.y,metal?7:5,p.art,side,clearance,nx,ny,rim,e),w);
    // Sides dim as they leave the camera. A narrow card flashes across as one comes round.
    c=c*(.45f+.55f*smooth(p.normal.z/.577f));
    float flash=curve((turn-.12f+.3f*p.s-.12f*p.h)/.13f)*(1-smooth((fabsf(turn)-.62f)/.3f));
    return c+(metal?glint*.16f:steel*.22f)*flash;
}
V shade(V p,V loc,int k,int axis){
    auto& box=boxes[k];
    auto& l=lighting[k][axis];
    int a=(axis+1)%3,b=(axis+2)%3;
    V m=loc*invdir(box.r);
    float u=(m[a]+1)*.5f,v=(m[b]+1)*.5f;
    if(mode==1&&a==2)u=1-(1-u)/.074f;
    if(mode==1&&b==2)v=1-(1-v)/.074f;
    V li0=l.sample(u,v);
    float ao=li0.x,key=li0.y;
    float bw=mode==1?1.05f:.63f;
    V fac=(loc.abs()-box.r+white*bw)*(1/bw);
    V ns;
    for(int j=0;j<3;j++)ns[j]=copysignf(sat(fac[j]),loc[j]);
    V n=box.b.screen(ns.unit());
    float x=(p.x-cx),y=p.y-cy;
    float s=x/height,t=y/height;
    float energy=.09f+.91f*bell((s+.02f)/.77f,(t+.025f)/.48f);
    float keyBeam=curve((.55f*s-t-.14f)/.21f);
    float refl=strip(n,{-0.47897f,-.82964f,.28662f},35);
    float gloss=strip(n,{-.06337f,-.68767f,.72325f},44);
    float rim=strip(n,{.67362f,-.13601f,.72624f},36);
    float edge=1-sq(n.dot(box.b.a[axis]));
    V c;
    if(mode==1){
        bool top=axis==2;
        float dist=box.r.z-loc.z;
        float lift=smooth((box.signal-.3f)*.65f);
        float cap=curve((s+.56f*t+.17f)/.265f);
        float q=top?1:expf(-dist/13.f);
        float oc=top?(.095f+.905f*ao):q*(axis==1?.29f:.135f);
        float e=(.09f+.9f*lift)*(li?.8f:1);
        float r=(.024f+.103f*keyBeam+.28f*cap*keyBeam+.1f*lift);
        V metal=mix(V{119,135,154},steel,sat(.25f+lift));
        c=metal*(r*oc*box.finish);
        c=c+glint*((.08f+.42f*keyBeam)*key*e*(top?.73f:.29f));
        c=c+steel*((.19f*keyBeam+.08f)*oc*gloss);
        c=c+(glint*((.85f*refl+.24f*gloss)*(.21f+.79f*keyBeam))+blue*(rim*.51f))*
             ((.12f+.88f*max(oc,key))*sat(7*edge));
        if(finished){
            float beam=bell((s+.48f)/.51f,(t-.47f*s-.15f)/.24f);
            float far=bell((s-.49f)/.5f,(t+.45f*s-.28f)/.22f);
            float beamE=li?.93f*far+beam:.8f*beam+far;
            float shadow=smooth((sqrtf(s*s+t*t)-.23f)/.25f);
            c=c*(.26f+beamE*.8f)*(.41f+.59f*shadow);
            float ink=(.4f+.58f*key)*(.20f+.8f*ao);
            float edgeLight=sat(8*edge)*(.17f+.83f*key);
            c=c+glint*(edgeLight*((.18f+.69f*refl+.57f*gloss)*(.23f+beamE)));
            c=c+steel*((.04f+.28f*beamE)*ink*(top?.76f:.12f)*box.finish);
            float bounce=bell((s+.04f)/.28f,(t-.20f)/.115f);
            c=c+V{132,163,192}*(q*oc*bounce*.44f);
        }
        if(finished){
            V d=iso.local(p-seat);
            float range=max(abs(d.x),abs(d.y))-radius;
            float close=smooth((range-2)/46.f);
            float drop=smooth((range-3)/95.f);
            c=c*(.28f+.72f*close)*(.72f+.28f*drop);
            float cold=expf(-abs(range)/21.f)*smooth((d.y+radius)/radius);
            c=c+steel*(cold*max(0.f,n.z)*.23f);
        }
        if(finished){
            V local=iso.local(p-seat);
            float dist=max(abs(local.x),abs(local.y))-radius;
            float softness=smooth((dist-9)/103);
            float distFromTop=box.r.z-loc.z;float tideLight=smooth((box.signal-.38f)/1.67f);
            float crest=curve((t+.22f*s-.083f)/.19f);
            float cover=smooth((s+1.38f)/.86f)*smooth((1.36f-s)/.65f);
            V enamel=li?V{145,169,198}:V{93,147,221};
            float silver=smooth((box.signal-1.31f)/.64f);
            float wall=expf(-max(0.f,dist-1.f)/24.f);
            c=c*.53f+mix(enamel,glint,silver)*((.11f+.85f*tideLight)*(.32f+.68f*crest)*
              (.13f+.87f*softness)*(top?.88f:expf(-distFromTop/35.f)*(axis==0?.22f:.43f)));
            c=c*(.3f+.7f*cover)+glint*(wall*(top?.21f:.05f));
            c=c+glint*(sat(edge*9)*(.28f+crest)*(.17f+.68f*key)*(.36f+gloss));
            {
                // Flag the back edge and direct a soft key over the foreground.
                float beam=curve((t+.13f*s-.18f)/.265f);
                float sideShadow=smooth((dist-1)/72);
                float backward=smooth((-p.y+210)/202);
                float falloff=smooth(1.45f-fabsf(s*.94f));
                float glossBand=curve((t-.1f)/.21f);
                c=c*(.17f+.83f*sideShadow)*(.54f+.46f*beam)+steel*(top*.074f*glossBand);
                // Upper water levels catch the blue card. Low areas stay neutral.
                float peak=smooth((box.signal-1.13f)/.76f);
                float light=curve((p.y-200+.08f*(p.x-cx))/166);
                V charge=li?V{115,151,194}:V{12,111,241};
                c=c+(charge+glint*(.13f*peak))*(peak*light*(li?.62f:.67f)*
                   (top?.91f:.42f*expf(-distFromTop/27.f)));
                c=c*(.58f+.42f*falloff)*(1-.64f*backward);
                float range=max(abs(local.x),abs(local.y))-radius;
                float contact=smooth(range/23);
                c=c*(.51f+.49f*contact)+V{80,106,134}*((1-contact)*.59f*oc);
                c=c*(.74f+.26f*smooth((local.y+radius)/radius));
                c=c*(1-(li?.06f:.15f)*smooth(s*3.4f)*glossBand);
            }
            c=c*(.22f+.78f*smooth((height+12-p.y)/145.f));
        }
        if(box.accent>0 && !finished){
            c=c+mix(blue,V{144,198,255},li?.68f:.1f)*((top?.68f:.35f)*q*(.44f+.56f*key));
        }
        c=c*(finished?.04f+energy*(li?.91f:1.02f):.16f+energy*.91f);
    }else{
        float value=.12f+smooth((box.signal+.21f)*.46f)*.65f;
        V tone=box.accent?blue:mix(V{73,118,172},glint,value);
        c=tone*((.24f+.69f*ao)*(.39f+.6f*key)*box.finish*value);
        c=c+glint*((refl+gloss+.41f*rim)*(.6f+.4f*key));
        c=c*(.07f+energy);
    }
    return c+ground;
}
V ray(float x,float y,const vector<int>& bin,float& depth){
    float a=(x-cx)/radius,b=(y-cy+.81649658f*lift)/radius;
    if(fabsf(a)<1.5f&&fabsf(b)<1.75f){
        float edge=outline.signedDistance(a,b);
        if(edge<0)return cube(a,b,edge);
    }
    V pos{x,y,2200};
    float t=1e6;
    int best=-1,axis=-1;
    for(int k:bin){
        auto& f=boxes[k];
        if(bounds[k].hi.z<2200-t)break;
        if(x<bounds[k].lo.x||x>bounds[k].hi.x||y<bounds[k].lo.y||y>bounds[k].hi.y)continue;
        V local=f.b.local(pos-f.o),dir=f.b.local(-Z);
        int a=0;
        float z=f.hit(local,invdir(dir),a);
        if(z<t){t=z;axis=a;best=k;}
    }
    if(best<0){depth=-435;return ground+V{24,28,34}*bell((x-cx)/350,(y-cy)/147);}
    V hit=pos-Z*t;
    depth=hit.z;
    return shade(hit,boxes[best].b.local(hit-boxes[best].o),best,axis);
}
// render <scale> <samples> <light samples> <folder> <frames> <first> <end> > frames.rgb
int main(int argc,char** argv){
    if(argc!=8){cerr<<"scale samples light folder frames first end\n";return 1;}
    float scale=atof(argv[1]);int samples=atoi(argv[2]),light=atoi(argv[3]);
    string dir=argv[4];
    int frames=atoi(argv[5]),first=atoi(argv[6]),end=atoi(argv[7]);
    width=1584;height=396;
    cx=width*.82f;cy=height*.492f;
    radius=height*.201f;
    ifstream table(dir+"/water");
    for(float& v:input)table>>v;
    if(!table||!ifstream(dir+"/faces",ios::binary).read((char*)face,sizeof(face)))return 1;
    enamelMap=findEdges();
    make_scene();
#ifdef _WIN32
    _setmode(_fileno(stdout),_O_BINARY);
#endif
    int nx=ceil(width/16.f),ny=ceil(height/16.f);
    int w=roundf(width*scale),h=roundf(height*scale);
    vector<unsigned char> picture(w*h*3);
    vector<V> exposure(w*h);
    vector<float> circle(w*h);
    for(int n=first;n<end;n++){
        pose(float(n)/frames);
        outline.build();
        bake(light);
        vector<vector<int>> bins(nx*ny);
        for(int i=1;i<(int)boxes.size();i++){
            auto& g=bounds[i];
            for(int a=max(0,int(g.lo.x/16));a<=min(nx-1,int(g.hi.x/16));a++)
                for(int b=max(0,int(g.lo.y/16));b<=min(ny-1,int(g.hi.y/16));b++)
                    bins[b*nx+a].push_back(i);
        }
        for(auto& b:bins)sort(b.begin(),b.end(),[](int j,int k){return bounds[j].hi.z>bounds[k].hi.z;});
        #pragma omp parallel for schedule(dynamic,8)
        for(int j=0;j<h;j++)for(int i=0;i<w;i++){
            V color;float depthSum=0;
            for(int s=0;s<samples;s++){
                float a=(s+.5f)/samples;
                float b=samples==16?(((s*7)%16)+.5f)/16.f:fmodf((s+.5f)*.618034f,1.f);
                float x=(i+a)/scale,y=(j+b)/scale;
                float depth=0;
                V c=ray(x,y,bins[min(nx-1,int(x/16))+nx*min(ny-1,int(y/16))],depth);
                depthSum+=depth;
                color=color+c*c;
            }
            int z=i+j*w;
            exposure[z]=color*(1.f/samples);
            circle[z]=scale*2.05f*smooth((fabsf(depthSum/samples)-108)/362.f);
        }
        // Integrate a small circular aperture in linearized light. Near-surface
        // samples are rejected across the silhouette to preserve the focus plane.
        #pragma omp parallel for schedule(dynamic,8)
        for(int j=0;j<h;j++)for(int i=0;i<w;i++){
            int z=i+j*w;
            V color=exposure[z];
            float spread=circle[z],sum=1;
            if(spread>.52f){
                int r=ceilf(spread);
                for(int a=max(-j,-r);a<=min(h-j-1,r);a++)
                    for(int b=max(-i,-r);b<=min(w-i-1,r);b++){
                        int o=z+a*w+b;
                        float dist=a*a+b*b;
                        if(!dist||dist>sq(spread+.5f))continue;
                        float coverage=sat(spread+.5f-sqrtf(dist));
                        float weight=coverage*sat(1.f+(circle[o]-spread)/max(.95f,spread));
                        color=color+exposure[o]*weight;
                        sum+=weight;
                    }
            }
            for(int k=0;k<3;k++){
                float v=sqrtf(color[k]/sum);
                if(v>231)v=231+24*(1-expf(-(v-231)/24));
                picture[3*(j*w+i)+k]=clamp(int(v+.5f),0,255);
            }
        }
        fwrite(picture.data(),1,picture.size(),stdout);
        fflush(stdout);
    }
}
