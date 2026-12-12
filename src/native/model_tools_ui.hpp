// App members: curated server-side finishing tools, inside the existing model manager.
bool modelToolsOpen=false;
json modelToolsData=json::object();
std::wstring toolStage(const std::string& stage){static const std::map<std::string,std::wstring> names={
 {"waiting_idle",L"기존 작업 완료 대기"},{"preflight",L"설치 환경 확인"},{"node_check",L"기존 설치 확인"},
 {"node_download",L"확장 기능 다운로드"},{"dependencies",L"필요한 패키지 설치"},{"model_check",L"모델 확인"},
 {"downloading",L"모델 다운로드"},{"verifying",L"파일 무결성 검사"},{"restarting",L"생성 엔진 재시작"},
 {"checking",L"설치 결과 확인"},{"completed",L"설치 완료"},{"restart_required",L"서버 재시작 필요"},
 {"failed",L"설치 실패"},{"cancelled",L"설치 중지"},{"interrupted",L"이전 설치 중단됨"}};
 auto it=names.find(stage);return it==names.end()?L"설치 준비":it->second;}
std::wstring toolError(const std::string& code){static const std::map<std::string,std::wstring> names={
 {"comfy_path_missing",L"서버의 ComfyUI 설치 위치를 확인하세요."},{"comfy_python_missing",L"ComfyUI 전용 Python 환경을 확인하세요."},
 {"tool_permission_denied",L"ComfyUI·모델 폴더의 쓰기 권한을 확인하고 서버 설치기의 복구를 실행하세요."},
 {"tool_command_missing",L"서버 설치기 복구로 Git·Python 실행 환경을 확인하세요."},
 {"tool_disk_full",L"설치 위치에 3GiB 이상 여유 공간이 필요합니다."},{"tool_command_failed",L"아래 기록에서 패키지 충돌 또는 다운로드 오류를 확인하세요."},
 {"model_hash_mismatch",L"파일 해시가 다릅니다. 다시 설치하세요."},{"existing_model_differs",L"같은 이름의 다른 모델을 보존했습니다. 서버에서 파일을 확인하세요."},
 {"tool_validation_failed",L"생성 엔진의 노드·모델 등록을 확인하지 못했습니다. 서버를 재시작한 뒤 새로고침하세요."},
 {"installation_interrupted",L"이전 설치가 중단됐습니다. 설치를 다시 눌러 이어서 진행하세요."},
 {"engine_restart_timeout",L"엔진 재시작을 확인하지 못했습니다. 서버 콘솔을 확인하세요."},
 {"dependency_plan_invalid",L"패키지의 고정 버전·무결성을 확인하지 못했습니다."},
 {"existing_dependency_changed",L"기존 패키지 버전이 바뀌었습니다. 서버 환경을 확인하세요."},
 {"opencv_environment_conflict",L"서버의 OpenCV 패키지 버전이 서로 다릅니다. 기존 환경을 먼저 정리하세요."}};
 auto it=names.find(code);return it==names.end()?(code.empty()?L"":L"설치 기록과 서버 환경을 확인하세요."):it->second;}
void toolsFetch(){modelRequest("tools_status","GET","/api/models/tools");}
void toolsInstall(const json& item){
 if(!modelsAdmin())throw std::runtime_error("관리자 또는 개발자 계정으로 설치하세요.");
 std::wstring text=wide(str(item,"title"))+L"을 서버에 설치합니다.\n라이선스: ";
 for(auto& value:item.value("licenses",json::array()))text+=wide(value.get<std::string>())+L" ";
 if(str(item,"id")=="anima_snapref")text+=L"\n비상업용 라이선스입니다. 개인·비상업용으로만 사용하세요.";text+=L"\n\n진행 중인 작업이 끝난 뒤 설치하며 새 생성 요청은 잠시 제한됩니다.\n기존 모델·패키지는 보존합니다. 계속할까요?";
 if(MessageBoxW(hwnd,text.c_str(),L"모델·도구 설치",MB_YESNO|MB_ICONINFORMATION)!=IDYES)return;
 modelRequest("tools_install","POST","/api/models/tools/"+str(item,"id")+"/install",{{"accept_licenses",true},{"restart_when_idle",true}});
}
void toolsReply(const json& data){
 modelBusy=false;modelNextPoll=GetTickCount64()+2000;
 if(flag(data,"failed")){modelPollFailed=true;modelMessage=L"보정 도구 정보를 확인하지 못했습니다. 서버 업데이트·관리 권한을 확인하세요.";return;}
 modelPollFailed=false;
 if(str(data,"action")=="tools_status"){
  auto body=data.value("reply",json::object());
  if(!body.contains("tools")||!body["tools"].is_array()||body["tools"].size()>16){modelMessage=L"서버 응답을 확인하지 못했습니다.";modelPollFailed=true;return;}
  auto previousJob=modelToolsData.value("job",json());bool wasCompleted=previousJob.is_object()&&str(previousJob,"state")=="completed";modelToolsData=body;modelMessage=flag(body,"configured")?L"":toolError(str(body,"reason"));
  auto currentJob=body.value("job",json());if(currentJob.is_object()&&str(currentJob,"state")=="completed"&&!wasCompleted){inventoryNext=0;capabilitiesRequest();}
 }else{modelMessage=L"요청을 접수했습니다.";modelNextPoll=0;}
 InvalidateRect(hwnd,nullptr,FALSE);
}
float toolsScrollMax()const{return std::max(0.f,float(modelToolsData.value("tools",json::array()).size())*112.f+460-std::max(80.f,height-310));}
void toolsPaint(Rect c){
 bool ready=!modelBusy&&!modelActive,installing=flag(modelToolsData,"installing");
 auto job=modelToolsData.value("job",json::object());if(!job.is_object())job=json::object();
 float half=(c.w-24)/2;
 button({c.x+8,118,half,25},L"상태 새로고침",[this]{modelPollFailed=false;toolsFetch();},false,ready);
 button({c.x+16+half,118,half,25},L"설치 중지",[this,job]{modelRequest("tools_stop","POST","/api/models/tools/stop",{{"expected_id",str(job,"id")}});},false,ready&&installing);
 Rect area{c.x+8,152,c.w-16,std::max(80.f,height-310)};
 auto rows=modelToolsData.value("tools",json::array());float content=rows.size()*112.f+460;
 modelScroll=std::clamp(modelScroll,0.f,std::max(0.f,content-area.h));
 renderer.target->PushAxisAlignedClip(area.d2d(),D2D1_ANTIALIAS_MODE_ALIASED);
 float y=area.y-modelScroll;
 for(auto& item:rows){
  Rect r{area.x,y,area.w,104};renderer.box(r,0x242426,0x333338,5);
  label(wide(str(item,"title")),{r.x+10,r.y+6,r.w-110,25},true,0xe5e5e7,13);
  label(flag(item,"ready")?L"사용 가능":flag(item,"nodes_loaded")?L"모델 설치 필요":L"설치 / 재시작 필요",{r.x+10,r.y+32,r.w-20,22},false,0xb5c2ff,11);
  label(wide(str(item,"description")),{r.x+10,r.y+57,r.w-20,22},false,0xccccd0,10);
  auto bytes=item.value("model_bytes",int64_t(0));label(L"모델 "+std::to_wstring(bytes/1024/1024)+L"MiB · 추가 패키지 용량 별도",{r.x+10,r.y+79,r.w-20,20},false,0x99999f,10);
  Rect action{r.x+r.w-90,r.y+7,80,28};
  if(action.y>=area.y&&action.y+action.h<=area.y+area.h)button(action,flag(item,"ready")?L"확인/복구":L"설치",[this,item]{toolsInstall(item);},true,ready&&!installing&&flag(modelToolsData,"configured")&&modelsAdmin());
  y+=112;
 }
 if(!job.empty()){
  label(toolStage(str(job,"stage")),{area.x+8,y+4,area.w-16,25},true,0xe5e5e7,12);y+=32;
  if(job.value("percent",json()).is_number()){
   double pct=std::clamp(job["percent"].get<double>(),0.,100.);
   renderer.box({area.x+8,y,area.w-16,4},0x333338,0,1);renderer.box({area.x+8,y,float((area.w-16)*pct/100),4},0xb5c2ff,0,1);
   label(std::to_wstring(int(pct))+L"%",{area.x+8,y+8,area.w-16,20},false,0xccccd0,11);y+=34;
  }
  auto error=toolError(str(job,"error"));if(!error.empty()){label(error,{area.x+8,y,area.w-16,42},false,0xf0b3b3,11);y+=46;}
  auto logs=job.value("logs",json::array());size_t first=logs.size()>8?logs.size()-8:0;
  for(size_t i=first;i<logs.size();++i){label(wide(str(logs[i],"message")),{area.x+8,y,area.w-16,34},false,0xccccd0,10);y+=36;}
 }
 renderer.target->PopAxisAlignedClip();
 label(modelMessage,{c.x+12,height-104,c.w-24,70},false,0xccccd0,11);
}
