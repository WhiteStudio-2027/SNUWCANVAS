#include "model.hpp"
#include <iostream>

int main(){
 try{
  auto root=snuw::fs::temp_directory_path()/L"snuw-anima-control-test";
  auto cfg=snuw::defaults(root);cfg["steps"]="31";
  cfg["workflow_profile"]="애니 · Anima + SnapRef";
  snuw::restoreModelPreferences(cfg,root,"기존 SDXL");
  auto wire=snuw::controls(cfg);
  if(wire["pipeline"]!="anima"||wire["steps"]!=28||wire["cfg"]!=4.5||wire["hires_enabled"]!=false||wire["snapref_mode"]!="cs")throw std::runtime_error("Anima defaults did not reach the API controls");
  if(cfg["width"]!="768"||cfg["height"]!="768"||wire.contains("checkpoint")||wire.contains("lora"))throw std::runtime_error("Anima assets or size leaked from SDXL");
  cfg["snapref_mode"]="혼합 · 실험적";cfg["snapref_fidelity"]="0.7";
  wire=snuw::controls(cfg);
  if(wire["snapref_mode"]!="mix"||wire["snapref_fidelity"]!=0.7)throw std::runtime_error("SnapRef mode or fidelity missing");
  cfg["workflow_profile"]="기존 SDXL";
  snuw::restoreModelPreferences(cfg,root,"애니 · Anima + SnapRef");
  wire=snuw::controls(cfg);
  if(cfg["steps"]!="31"||wire.contains("snapref_mode"))throw std::runtime_error("SDXL preferences were not restored");
  std::cout<<"Anima controls, mode conversion and SDXL restoration passed\n";return 0;
 }catch(const std::exception& error){std::cerr<<error.what()<<'\n';return 1;}
}
