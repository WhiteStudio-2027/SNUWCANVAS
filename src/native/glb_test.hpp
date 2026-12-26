#pragma once
#include "glb_model.hpp"
namespace snuw {
inline std::string buildTestGlb(const json& extra=json::object(),bool withColors=true){
 const float cube[8][3]={{-.5f,-.5f,-.5f},{.5f,-.5f,-.5f},{.5f,.5f,-.5f},{-.5f,.5f,-.5f},{-.5f,-.5f,.5f},{.5f,-.5f,.5f},{.5f,.5f,.5f},{-.5f,.5f,.5f}};
 const uint16_t faces[36]={0,2,1,0,3,2,4,5,6,4,6,7,0,1,5,0,5,4,3,6,2,3,7,6,0,4,7,0,7,3,1,2,6,1,6,5};
 std::string bin;bin.append(reinterpret_cast<const char*>(cube),sizeof cube);
 for(int i=0;i<8;i++){uint8_t c[4]={uint8_t(40+i*25),uint8_t(200-i*20),uint8_t(90+i*10),255};bin.append(reinterpret_cast<const char*>(c),4);}
 bin.append(reinterpret_cast<const char*>(faces),sizeof faces);while(bin.size()%4)bin.push_back('\0');
 json g={{"asset",{{"version","2.0"}}},{"scene",0},{"scenes",json::array({{{"nodes",json::array({0})}}})},
  {"nodes",json::array({{{"mesh",0},{"translation",json::array({1,2,3})},{"scale",json::array({2,2,2})}}})},
  {"buffers",json::array({{{"byteLength",bin.size()}}})},
  {"bufferViews",json::array({{{"buffer",0},{"byteOffset",0},{"byteLength",96}},{{"buffer",0},{"byteOffset",96},{"byteLength",32}},{{"buffer",0},{"byteOffset",128},{"byteLength",72}}})},
  {"accessors",json::array({{{"bufferView",0},{"componentType",5126},{"count",8},{"type","VEC3"}},{{"bufferView",1},{"componentType",5121},{"normalized",true},{"count",8},{"type","VEC4"}},{{"bufferView",2},{"componentType",5123},{"count",36},{"type","SCALAR"}}})},
  {"meshes",json::array({{{"primitives",json::array({{{"attributes",{{"POSITION",0}}},{"indices",2},{"mode",4}}})}}})}};
 if(withColors)g["meshes"][0]["primitives"][0]["attributes"]["COLOR_0"]=1;
 for(auto it=extra.begin();it!=extra.end();++it)g[it.key()]=it.value();
 auto text=g.dump();while(text.size()%4)text.push_back(' ');
 auto u32=[](uint32_t v){return std::string(reinterpret_cast<const char*>(&v),4);};
 std::string out="glTF"+u32(2)+u32(uint32_t(12+8+text.size()+8+bin.size()));out+=u32(uint32_t(text.size()))+u32(0x4E4F534A)+text;out+=u32(uint32_t(bin.size()))+u32(0x004E4942)+bin;return out;}
// GLB 읽기, 변환 적용, 렌더링, 잘못된 파일 처리를 검증한다 (--glb-test <폴더>)
inline int glbTest(const fs::path& folder){
 try{fs::create_directories(folder);CoInitializeEx(nullptr,COINIT_APARTMENTTHREADED);
  Mesh3D mesh;std::string error;auto bytes=buildTestGlb();if(!loadGlb(bytes,mesh,error))throw std::runtime_error("valid glb rejected: "+error);
  if(mesh.vertices()!=8||mesh.triangles()!=12||!mesh.hasColors())throw std::runtime_error("mesh counts wrong");
  const float lo[3]={0,1,2},hi[3]={2,3,4};for(int a=0;a<3;a++)if(std::fabs(mesh.lo[a]-lo[a])>1e-4f||std::fabs(mesh.hi[a]-hi[a])>1e-4f)throw std::runtime_error("node transform not applied");
  std::vector<uint8_t> one,two;renderMesh(mesh,.6f,.4f,1.f,128,128,one);renderMesh(mesh,.6f,.4f,1.f,128,128,two);if(one!=two)throw std::runtime_error("render not deterministic");
  size_t covered=0;for(size_t i=3;i<one.size();i+=4)if(one[i])covered++;if(covered<1500||covered>128*128*.8)throw std::runtime_error("render coverage unexpected: "+std::to_string(covered));
  std::vector<uint8_t> turned;renderMesh(mesh,1.9f,-.5f,1.f,128,128,turned);if(turned==one)throw std::runtime_error("rotation has no effect");
  std::vector<uint8_t> fast;renderMesh(mesh,.6f,.4f,1.f,128,128,fast,4);size_t fastCovered=0;for(size_t i=3;i<fast.size();i+=4)if(fast[i])fastCovered++;if(!fastCovered||fastCovered>covered)throw std::runtime_error("stride render wrong");
  Mesh3D plain;if(!loadGlb(buildTestGlb(json::object(),false),plain,error)||plain.hasColors())throw std::runtime_error("mesh without colors failed");
  Mesh3D bad;if(loadGlb("not a glb at all, just text",bad,error)||error.empty())throw std::runtime_error("garbage accepted");
  if(loadGlb(bytes.substr(0,bytes.size()/2),bad,error))throw std::runtime_error("truncated accepted");
  error.clear();if(loadGlb(buildTestGlb({{"extensionsRequired",json::array({"KHR_draco_mesh_compression"})}}),bad,error)||error.find("Draco")==std::string::npos)throw std::runtime_error("draco not reported");
  atomicWrite(folder/"glb-result.json",json{{"ok",true},{"covered",covered}}.dump(2));return 0;
 }catch(const std::exception& e){atomicWrite(folder/"glb-result.json",json{{"ok",false},{"error",e.what()}}.dump(2));return 1;}}
}
