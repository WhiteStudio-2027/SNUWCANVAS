#pragma once
// GLB(glTF 2.0 binary) 읽기와 소프트웨어 미리보기 렌더러. GPU·외부 라이브러리 없이 BGRA 버퍼로 그린다.
#include "common.hpp"
namespace snuw {
struct Mesh3D{
 std::vector<float> pos,nrm,uv;std::vector<uint8_t> col;std::vector<uint32_t> idx;int texW=0,texH=0;std::vector<uint8_t> tex;
 float base[4]={.78f,.8f,.9f,1.f};float lo[3]={0,0,0},hi[3]={0,0,0};
 size_t vertices()const{return pos.size()/3;}size_t triangles()const{return idx.size()/3;}bool hasNormals()const{return nrm.size()==pos.size();}
 bool hasColors()const{return col.size()==vertices()*4;}bool hasTexture()const{return texW>0&&texH>0&&uv.size()==vertices()*2&&!tex.empty();}
};
namespace glb {
struct Mat{float m[16];};
inline Mat identity(){Mat r{};r.m[0]=r.m[5]=r.m[10]=r.m[15]=1;return r;}
inline Mat multiply(const Mat& a,const Mat& b){Mat r{};for(int c=0;c<4;c++)for(int row=0;row<4;row++){float s=0;for(int k=0;k<4;k++)s+=a.m[k*4+row]*b.m[c*4+k];r.m[c*4+row]=s;}return r;}
inline Mat fromNode(const json& node){if(node.contains("matrix")&&node["matrix"].is_array()&&node["matrix"].size()==16){Mat r{};for(int i=0;i<16;i++)r.m[i]=node["matrix"][i].get<float>();return r;}
 float t[3]={0,0,0},s[3]={1,1,1},q[4]={0,0,0,1};auto vec=[&](const char* key,float* out,int n){if(node.contains(key)&&node[key].is_array()&&int(node[key].size())==n)for(int i=0;i<n;i++)out[i]=node[key][i].get<float>();};vec("translation",t,3);vec("scale",s,3);vec("rotation",q,4);
 float x=q[0],y=q[1],z=q[2],w=q[3];Mat r=identity();r.m[0]=(1-2*(y*y+z*z))*s[0];r.m[1]=(2*(x*y+z*w))*s[0];r.m[2]=(2*(x*z-y*w))*s[0];r.m[4]=(2*(x*y-z*w))*s[1];r.m[5]=(1-2*(x*x+z*z))*s[1];r.m[6]=(2*(y*z+x*w))*s[1];r.m[8]=(2*(x*z+y*w))*s[2];r.m[9]=(2*(y*z-x*w))*s[2];r.m[10]=(1-2*(x*x+y*y))*s[2];r.m[12]=t[0];r.m[13]=t[1];r.m[14]=t[2];return r;}
inline uint32_t le32(const std::string& s,size_t at){if(at+4>s.size())throw std::runtime_error("GLB 파일이 잘렸습니다.");uint32_t v;memcpy(&v,s.data()+at,4);return v;}
struct Reader{const json& g;const std::string& bin;
 size_t comps(const std::string& type)const{if(type=="SCALAR")return 1;if(type=="VEC2")return 2;if(type=="VEC3")return 3;if(type=="VEC4")return 4;throw std::runtime_error("지원하지 않는 데이터 형식입니다.");}
 // 접근자를 float 배열로 읽는다 (정규화 정수는 0..1 / -1..1 로 변환).
 std::vector<float> floats(int accessor,size_t* width=nullptr)const{auto& a=g.at("accessors").at(size_t(accessor));if(a.contains("sparse"))throw std::runtime_error("sparse 데이터는 지원하지 않습니다.");size_t n=a.at("count").get<size_t>(),k=comps(a.at("type").get<std::string>());if(width)*width=k;int ct=a.at("componentType").get<int>();bool normalized=a.value("normalized",false);size_t size=ct==5126||ct==5125?4:(ct==5122||ct==5123)?2:1;
  auto& view=g.at("bufferViews").at(a.at("bufferView").get<size_t>());size_t start=view.value("byteOffset",size_t(0))+a.value("byteOffset",size_t(0)),stride=view.value("byteStride",size_t(0));if(!stride)stride=size*k;if(n&&start+(n-1)*stride+size*k>bin.size())throw std::runtime_error("GLB 데이터 범위 오류입니다.");
  std::vector<float> out(n*k);for(size_t i=0;i<n;i++)for(size_t c=0;c<k;c++){const char* p=bin.data()+start+i*stride+c*size;float v=0;switch(ct){case 5126:{float f;memcpy(&f,p,4);v=f;break;}case 5120:{int8_t x;memcpy(&x,p,1);v=normalized?std::max(float(x)/127.f,-1.f):float(x);break;}case 5121:{uint8_t x;memcpy(&x,p,1);v=normalized?float(x)/255.f:float(x);break;}case 5122:{int16_t x;memcpy(&x,p,2);v=normalized?std::max(float(x)/32767.f,-1.f):float(x);break;}case 5123:{uint16_t x;memcpy(&x,p,2);v=normalized?float(x)/65535.f:float(x);break;}case 5125:{uint32_t x;memcpy(&x,p,4);v=float(x);break;}default:throw std::runtime_error("지원하지 않는 숫자 형식입니다.");}out[i*k+c]=v;}return out;}
 std::vector<uint32_t> indices(int accessor)const{auto& a=g.at("accessors").at(size_t(accessor));size_t n=a.at("count").get<size_t>();int ct=a.at("componentType").get<int>();size_t size=ct==5125?4:ct==5123?2:1;auto& view=g.at("bufferViews").at(a.at("bufferView").get<size_t>());size_t start=view.value("byteOffset",size_t(0))+a.value("byteOffset",size_t(0)),stride=view.value("byteStride",size_t(0));if(!stride)stride=size;if(n&&start+(n-1)*stride+size>bin.size())throw std::runtime_error("GLB 인덱스 범위 오류입니다.");
  std::vector<uint32_t> out(n);for(size_t i=0;i<n;i++){const char* p=bin.data()+start+i*stride;if(ct==5125){uint32_t x;memcpy(&x,p,4);out[i]=x;}else if(ct==5123){uint16_t x;memcpy(&x,p,2);out[i]=x;}else if(ct==5121){out[i]=uint8_t(*p);}else throw std::runtime_error("지원하지 않는 인덱스 형식입니다.");}return out;}
};
inline bool decodeTexture(const std::string& bytes,int& w,int& h,std::vector<uint8_t>& bgra){Com<IWICImagingFactory> wic;if(FAILED(CoCreateInstance(CLSID_WICImagingFactory,nullptr,CLSCTX_INPROC_SERVER,IID_PPV_ARGS(&wic))))return false;Com<IWICStream> stream;if(FAILED(wic->CreateStream(&stream))||FAILED(stream->InitializeFromMemory((BYTE*)bytes.data(),DWORD(bytes.size()))))return false;Com<IWICBitmapDecoder> decoder;if(FAILED(wic->CreateDecoderFromStream(stream.Get(),nullptr,WICDecodeMetadataCacheOnDemand,&decoder)))return false;Com<IWICBitmapFrameDecode> frame;if(FAILED(decoder->GetFrame(0,&frame)))return false;UINT uw=0,uh=0;if(FAILED(frame->GetSize(&uw,&uh))||!uw||!uh||uint64_t(uw)*uh>64000000ull)return false;
 // 너무 큰 텍스처는 미리보기용으로 줄인다.
 UINT tw=uw,th=uh;const UINT limit=2048;if(std::max(uw,uh)>limit){double s=double(limit)/std::max(uw,uh);tw=std::max<UINT>(1,UINT(uw*s));th=std::max<UINT>(1,UINT(uh*s));}
 Com<IWICBitmapScaler> scaler;Com<IWICFormatConverter> converter;if(FAILED(wic->CreateFormatConverter(&converter)))return false;IWICBitmapSource* source=frame.Get();if(tw!=uw||th!=uh){if(FAILED(wic->CreateBitmapScaler(&scaler))||FAILED(scaler->Initialize(frame.Get(),tw,th,WICBitmapInterpolationModeFant)))return false;source=scaler.Get();}
 if(FAILED(converter->Initialize(source,GUID_WICPixelFormat32bppBGRA,WICBitmapDitherTypeNone,nullptr,0,WICBitmapPaletteTypeCustom)))return false;bgra.resize(size_t(tw)*th*4);if(FAILED(converter->CopyPixels(nullptr,tw*4,UINT(bgra.size()),bgra.data())))return false;w=int(tw);h=int(th);return true;}
}
// GLB 바이트를 메시로 읽는다. 실패하면 false 와 사용자용 메시지를 돌려준다.
inline bool loadGlb(const std::string& bytes,Mesh3D& mesh,std::string& error){
 try{
  if(bytes.size()<20||bytes.compare(0,4,"glTF")!=0)throw std::runtime_error("GLB 파일이 아닙니다.");
  if(glb::le32(bytes,4)!=2)throw std::runtime_error("지원하지 않는 glTF 버전입니다.");
  size_t at=12;std::string jsonText,bin;while(at+8<=bytes.size()){uint32_t length=glb::le32(bytes,at),type=glb::le32(bytes,at+4);at+=8;if(at+length>bytes.size())throw std::runtime_error("GLB 파일이 잘렸습니다.");if(type==0x4E4F534A)jsonText.assign(bytes,at,length);else if(type==0x004E4942&&bin.empty())bin.assign(bytes,at,length);at+=(length+3)&~size_t(3);}
  if(jsonText.empty())throw std::runtime_error("GLB 정보가 없습니다.");auto g=json::parse(jsonText);
  if(g.contains("extensionsRequired"))for(auto& e:g["extensionsRequired"])if(e.is_string()&&(e.get<std::string>()=="KHR_draco_mesh_compression"||e.get<std::string>()=="EXT_meshopt_compression"))throw std::runtime_error("압축된 GLB(Draco/Meshopt)는 미리보기를 지원하지 않습니다. 파일은 저장할 수 있습니다.");
  glb::Reader reader{g,bin};Mesh3D out;bool first=true;
  // 장면의 노드를 따라가며 변환을 적용한다.
  std::vector<std::pair<int,glb::Mat>> stack;if(g.contains("scenes")&&!g["scenes"].empty()&&g["scenes"][size_t(std::min<int>(g.value("scene",0),int(g["scenes"].size())-1))].contains("nodes")){for(auto& n:g["scenes"][size_t(std::min<int>(g.value("scene",0),int(g["scenes"].size())-1))]["nodes"])stack.push_back({n.get<int>(),glb::identity()});}else if(g.contains("nodes"))for(size_t i=0;i<g["nodes"].size();i++)stack.push_back({int(i),glb::identity()});
  int guard=0;while(!stack.empty()&&guard++<100000){auto [index,parent]=stack.back();stack.pop_back();if(index<0||size_t(index)>=g["nodes"].size())continue;auto& node=g["nodes"][size_t(index)];auto world=glb::multiply(parent,glb::fromNode(node));if(node.contains("children"))for(auto& c:node["children"])stack.push_back({c.get<int>(),world});
   if(!node.contains("mesh"))continue;auto& m=g.at("meshes").at(node["mesh"].get<size_t>());
   for(auto& prim:m.at("primitives")){if(prim.value("mode",4)!=4||!prim.contains("attributes")||!prim["attributes"].contains("POSITION"))continue;size_t width=0;auto p=reader.floats(prim["attributes"]["POSITION"].get<int>(),&width);if(width!=3)continue;size_t n=p.size()/3,base=out.vertices();
    for(size_t i=0;i<n;i++){float x=p[i*3],y=p[i*3+1],z=p[i*3+2];out.pos.push_back(world.m[0]*x+world.m[4]*y+world.m[8]*z+world.m[12]);out.pos.push_back(world.m[1]*x+world.m[5]*y+world.m[9]*z+world.m[13]);out.pos.push_back(world.m[2]*x+world.m[6]*y+world.m[10]*z+world.m[14]);}
    bool normals=prim["attributes"].contains("NORMAL");if(normals){auto nn=reader.floats(prim["attributes"]["NORMAL"].get<int>());if(nn.size()==n*3){for(size_t i=0;i<n;i++){float x=nn[i*3],y=nn[i*3+1],z=nn[i*3+2];float a=world.m[0]*x+world.m[4]*y+world.m[8]*z,b=world.m[1]*x+world.m[5]*y+world.m[9]*z,c=world.m[2]*x+world.m[6]*y+world.m[10]*z;float l=std::sqrt(a*a+b*b+c*c);if(l>0){a/=l;b/=l;c/=l;}out.nrm.push_back(a);out.nrm.push_back(b);out.nrm.push_back(c);}}else normals=false;}
    if(!normals&&!out.nrm.empty())out.nrm.resize(out.pos.size(),0.f);
    // 색: COLOR_0, 없으면 재질 기본색
    float factor[4]={1,1,1,1};int textureIndex=-1;if(prim.contains("material")){auto& mat=g["materials"].at(prim["material"].get<size_t>());if(mat.contains("pbrMetallicRoughness")){auto& pbr=mat["pbrMetallicRoughness"];if(pbr.contains("baseColorFactor")&&pbr["baseColorFactor"].size()==4)for(int i=0;i<4;i++)factor[i]=pbr["baseColorFactor"][i].get<float>();if(pbr.contains("baseColorTexture"))textureIndex=pbr["baseColorTexture"].value("index",-1);}}
    if(first){for(int i=0;i<4;i++)out.base[i]=factor[i];}
    if(prim["attributes"].contains("COLOR_0")){size_t cw=0;auto cc=reader.floats(prim["attributes"]["COLOR_0"].get<int>(),&cw);if(cc.size()/std::max<size_t>(cw,1)==n&&(cw==3||cw==4)){if(out.col.size()<base*4)out.col.resize(base*4,255);for(size_t i=0;i<n;i++){for(int c=0;c<3;c++)out.col.push_back(uint8_t(std::clamp(cc[i*cw+c]*factor[c],0.f,1.f)*255.f+.5f));out.col.push_back(cw==4?uint8_t(std::clamp(cc[i*cw+3],0.f,1.f)*255.f+.5f):255);}}}
    else if(!out.col.empty())out.col.resize((base+n)*4,255);
    if(textureIndex>=0&&prim["attributes"].contains("TEXCOORD_0")&&out.tex.empty()){try{auto& tex=g["textures"].at(size_t(textureIndex));auto& img=g["images"].at(tex.at("source").get<size_t>());if(img.contains("bufferView")){auto& view=g["bufferViews"].at(img["bufferView"].get<size_t>());size_t start=view.value("byteOffset",size_t(0)),len=view.at("byteLength").get<size_t>();if(start+len<=bin.size()){std::string data(bin,start,len);int tw=0,th=0;std::vector<uint8_t> pixels;if(glb::decodeTexture(data,tw,th,pixels)){out.texW=tw;out.texH=th;out.tex=std::move(pixels);}}}}catch(...){}}
    if(prim["attributes"].contains("TEXCOORD_0")){size_t uw=0;auto uv=reader.floats(prim["attributes"]["TEXCOORD_0"].get<int>(),&uw);if(uw==2&&uv.size()==n*2){if(out.uv.size()<base*2)out.uv.resize(base*2,0.f);out.uv.insert(out.uv.end(),uv.begin(),uv.end());}}else if(!out.uv.empty())out.uv.resize((base+n)*2,0.f);
    std::vector<uint32_t> ids;if(prim.contains("indices"))ids=reader.indices(prim["indices"].get<int>());else{ids.resize(n);for(size_t i=0;i<n;i++)ids[i]=uint32_t(i);}
    for(size_t i=0;i+2<ids.size();i+=3){if(ids[i]>=n||ids[i+1]>=n||ids[i+2]>=n)continue;out.idx.push_back(uint32_t(base+ids[i]));out.idx.push_back(uint32_t(base+ids[i+1]));out.idx.push_back(uint32_t(base+ids[i+2]));}
    first=false;}}
  if(out.pos.empty()||out.idx.empty())throw std::runtime_error("표시할 수 있는 3D 형상이 없습니다.");
  if(!out.nrm.empty()&&out.nrm.size()!=out.pos.size())out.nrm.clear();if(!out.uv.empty()&&out.uv.size()!=out.vertices()*2)out.uv.clear();if(!out.col.empty()&&out.col.size()!=out.vertices()*4)out.col.clear();
  for(int a=0;a<3;a++){out.lo[a]=1e30f;out.hi[a]=-1e30f;}for(size_t i=0;i<out.vertices();i++)for(int a=0;a<3;a++){out.lo[a]=std::min(out.lo[a],out.pos[i*3+a]);out.hi[a]=std::max(out.hi[a],out.pos[i*3+a]);}
  mesh=std::move(out);return true;
 }catch(const std::exception& e){error=e.what();return false;}}
// 회전(yaw: 좌우, pitch: 위아래)·확대를 적용해 BGRA 버퍼(알파 0 배경)로 그린다. stride>1 이면 삼각형을 건너뛰어 빠르게 그린다.
inline void renderMesh(const Mesh3D& m,float yaw,float pitch,float zoom,int W,int H,std::vector<uint8_t>& out,size_t stride=1){
 out.assign(size_t(W)*H*4,0);if(m.pos.empty()||m.idx.empty()||W<8||H<8)return;std::vector<float> depth(size_t(W)*H,-1e30f);
 float cx0=(m.lo[0]+m.hi[0])/2,cy0=(m.lo[1]+m.hi[1])/2,cz0=(m.lo[2]+m.hi[2])/2;float ex=m.hi[0]-m.lo[0],ey=m.hi[1]-m.lo[1],ez=m.hi[2]-m.lo[2];float radius=std::max(1e-6f,.5f*std::sqrt(ex*ex+ey*ey+ez*ez));
 float cy=std::cos(yaw),sy=std::sin(yaw),cp=std::cos(pitch),sp=std::sin(pitch);float scale=zoom*.5f*std::min(W,H)*.94f/radius;float ox=W/2.f,oy=H/2.f;
 size_t n=m.vertices();std::vector<float> sx(n),sy2(n),sz(n);std::vector<float> nx,ny,nz;bool smooth=m.hasNormals();if(smooth){nx.resize(n);ny.resize(n);nz.resize(n);}
 for(size_t i=0;i<n;i++){float x=m.pos[i*3]-cx0,y=m.pos[i*3+1]-cy0,z=m.pos[i*3+2]-cz0;float x1=cy*x+sy*z,z1=-sy*x+cy*z;float y2=cp*y-sp*z1,z2=sp*y+cp*z1;sx[i]=ox+x1*scale;sy2[i]=oy-y2*scale;sz[i]=z2*scale;
  if(smooth){float a=m.nrm[i*3],b=m.nrm[i*3+1],c=m.nrm[i*3+2];float a1=cy*a+sy*c,c1=-sy*a+cy*c;float b2=cp*b-sp*c1,c2=sp*b+cp*c1;nx[i]=a1;ny[i]=b2;nz[i]=c2;}}
 const float lx=.35f,ly=.55f,lz=.76f;float ll=std::sqrt(lx*lx+ly*ly+lz*lz);const float L[3]={lx/ll,ly/ll,lz/ll};
 auto shade=[&](float nxv,float nyv,float nzv){float l=std::sqrt(nxv*nxv+nyv*nyv+nzv*nzv);if(l>0){nxv/=l;nyv/=l;nzv/=l;}if(nzv<0){nxv=-nxv;nyv=-nyv;nzv=-nzv;}float d=std::max(0.f,nxv*L[0]+nyv*L[1]+nzv*L[2]);float spec=std::pow(std::max(0.f,nzv),24.f)*.08f;return .30f+.70f*d+spec;};
 size_t tris=m.triangles();if(stride<1)stride=1;
 for(size_t t=0;t<tris;t+=stride){uint32_t i0=m.idx[t*3],i1=m.idx[t*3+1],i2=m.idx[t*3+2];float x0=sx[i0],y0=sy2[i0],x1=sx[i1],y1=sy2[i1],x2=sx[i2],y2=sy2[i2];
  float area=(x1-x0)*(y2-y0)-(x2-x0)*(y1-y0);if(std::fabs(area)<1e-8f)continue;int minx=std::max(0,int(std::floor(std::min({x0,x1,x2})))),maxx=std::min(W-1,int(std::ceil(std::max({x0,x1,x2})))),miny=std::max(0,int(std::floor(std::min({y0,y1,y2})))),maxy=std::min(H-1,int(std::ceil(std::max({y0,y1,y2}))));if(minx>maxx||miny>maxy)continue;
  float fnx=0,fny=0,fnz=0;if(!smooth){float ax=sx[i1]-sx[i0],ay=-(sy2[i1]-sy2[i0]),az=sz[i1]-sz[i0],bx=sx[i2]-sx[i0],by=-(sy2[i2]-sy2[i0]),bz=sz[i2]-sz[i0];fnx=ay*bz-az*by;fny=az*bx-ax*bz;fnz=ax*by-ay*bx;float fl=std::sqrt(fnx*fnx+fny*fny+fnz*fnz);if(fl>0){fnx/=fl;fny/=fl;fnz/=fl;}}
  float inv=1.f/area;
  for(int py=miny;py<=maxy;py++)for(int px=minx;px<=maxx;px++){float fx=px+.5f,fy=py+.5f;float w0=((x1-fx)*(y2-fy)-(x2-fx)*(y1-fy))*inv,w1=((x2-fx)*(y0-fy)-(x0-fx)*(y2-fy))*inv,w2=1.f-w0-w1;if(w0<-1e-4f||w1<-1e-4f||w2<-1e-4f)continue;float z=w0*sz[i0]+w1*sz[i1]+w2*sz[i2];size_t o=size_t(py)*W+px;if(z<=depth[o])continue;depth[o]=z;
   float r,gc,b;
   if(m.hasTexture()){float u=w0*m.uv[i0*2]+w1*m.uv[i1*2]+w2*m.uv[i2*2],v=w0*m.uv[i0*2+1]+w1*m.uv[i1*2+1]+w2*m.uv[i2*2+1];u-=std::floor(u);v-=std::floor(v);int tx=std::clamp(int(u*m.texW),0,m.texW-1),ty=std::clamp(int(v*m.texH),0,m.texH-1);const uint8_t* p=&m.tex[(size_t(ty)*m.texW+tx)*4];b=p[0]/255.f;gc=p[1]/255.f;r=p[2]/255.f;r*=m.base[0];gc*=m.base[1];b*=m.base[2];}
   else if(m.hasColors()){r=(w0*m.col[i0*4]+w1*m.col[i1*4]+w2*m.col[i2*4])/255.f;gc=(w0*m.col[i0*4+1]+w1*m.col[i1*4+1]+w2*m.col[i2*4+1])/255.f;b=(w0*m.col[i0*4+2]+w1*m.col[i1*4+2]+w2*m.col[i2*4+2])/255.f;}
   else{r=m.base[0];gc=m.base[1];b=m.base[2];}
   float light=smooth?shade(w0*nx[i0]+w1*nx[i1]+w2*nx[i2],w0*ny[i0]+w1*ny[i1]+w2*ny[i2],w0*nz[i0]+w1*nz[i1]+w2*nz[i2]):shade(fnx,fny,fnz);
   auto to8=[&](float v){return uint8_t(std::clamp(v*light,0.f,1.f)*255.f+.5f);};out[o*4]=to8(b);out[o*4+1]=to8(gc);out[o*4+2]=to8(r);out[o*4+3]=255;}}
}
}
