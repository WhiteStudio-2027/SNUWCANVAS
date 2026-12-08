#include "model.hpp"
#include <iostream>
using namespace snuw;
int wmain(int argc,wchar_t** argv){try{
 auto cfg=defaults(argc>1?fs::path(argv[1]):fs::temp_directory_path());
 cfg["workflow_profile"]="기존 SDXL";cfg["render_mode"]="기본";
 auto original=cfg;auto base=controls(cfg);
 if(base["quality_mode"]!="balanced"||base["detailer_enabled"]!=false||base.contains("finish_mode"))throw std::runtime_error("Normal request leaked a finishing operation");
 if(cfg!=original)throw std::runtime_error("Serialization changed user settings");
 cfg["_finish_request"]="tiled";cfg["detailer_enabled"]="켜기";
 auto finish=controls(cfg);if(finish["finish_mode"]!="tiled"||finish["detailer_enabled"]!=true)throw std::runtime_error("Finishing controls were not transmitted");
 cfg.erase("_finish_request");cfg["workflow_profile"]="문장·실사 · FLUX 빠르게";applyModelSettings(cfg,true);
 auto flux=controls(cfg);if(flux.contains("detailer_enabled")||flux["steps"]!=4)throw std::runtime_error("SDXL finishing leaked into FLUX");
 std::cout<<"quality controls passed\n";return 0;
 }catch(const std::exception& error){std::cerr<<error.what();return 1;}}
