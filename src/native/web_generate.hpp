// 이미지 생성 화면(page 0)의 React 연결. App 클래스 본문 안에서 web_print3d.hpp 다음에 include 된다.
// webAllowed 는 실제 창에서만 켜지며, 꺼져 있거나 WebView2 가 실패하면 네이티브 화면을 그대로 쓴다.
bool webGenerate()const{return page==0&&webAllowed&&!webFailed&&flag(store->settings,"ui_web_generate",true);}
void webSetClassic(bool classic){save();store->settings["ui_web_generate"]=!classic;store->save();rebuild(false);webSync();}
std::string webPromptKey()const{return store->workspaceScope+"|"+store->active+"|"+store->activePanelId();}
static const std::vector<std::string>& webProfiles(){static const std::vector<std::string> list={"기존 SDXL","애니 · Illustrious XL","애니 · Anima","문장·실사 · FLUX 빠르게","문장·실사 · FLUX 고품질","픽셀아트"};return list;}
static const std::vector<std::string>& webPixelSizes(){static const std::vector<std::string> list={"16","32","48","64","96","128","192","256"};return list;}
std::wstring webSuggestText;int webSuggestSeq=0;
// 지칭어 자동완성: 커서 앞 글자만 받아 네이티브 화면과 같은 규칙으로 후보를 고른다.
json webSuggestions(){
 if(webSuggestText.empty()||!developer()||modelId(store->settings)=="pixel_art")return nullptr;
 auto completion=entityPrefix(webSuggestText);if(!completion.valid)return nullptr;
 auto scope=entityScope();if(entityCacheScope!=scope){entityCancel=true;entityNames=json::array();entityLoaded=false;entityCacheScope=scope;entityRefreshAt=0;}
 if(!entityLoaded||GetTickCount64()>=entityRefreshAt){loadEntityNames();if(!entityLoaded)return nullptr;}
 json names=json::array();for(auto& name:matchingEntities(entityNames,completion.query))names.push_back(utf8(name));
 return names.empty()?json(nullptr):json{{"seq",webSuggestSeq},{"begin",completion.begin},{"names",std::move(names)}};
}
// 입력 도구(파일·표정)가 입력란 없이도 프롬프트를 바꿀 수 있게 한다.
void webPutPrompt(std::wstring value,bool negativeText){value.erase(std::remove(value.begin(),value.end(),L'\r'),value.end());if(negativeText)store->state["negative"]=utf8(value);else webEditPrompt(value);}
void webSetLayout(const json& c){
 auto number=[&](const char* key,float& target,float low,float high){auto value=c.value(key,json());if(value.is_number())target=std::clamp(value.get<float>(),low,high);};
 number("editor",customEditorWidth,0,1400);number("gallery",galleryRatio,.15f,.65f);number("thumb",thumbnailSize,100,320);
 if(c.value("center",json()).is_boolean())centerOpen=c["center"].get<bool>();
 fitWorkspace();rememberWorkspace();store->save();
}
json webGenerateState(){
 auto& s=store->settings;bool pixel=modelId(s)=="pixel_art";size_t queued;{std::lock_guard lock(engine->mutex);queued=engine->tasks.size();}
 json tabs=json::array();for(auto& row:sections)tabs.push_back(utf8(row.second));
 auto found=selected.empty()?paths.end():std::find(paths.begin(),paths.end(),selected);int index=found==paths.end()?-1:int(found-paths.begin());
 json groups=json::array();if(galleryAllProjects)for(auto& group:galleryGroups)groups.push_back({{"name",utf8(group.name)},{"count",group.count}});
 std::error_code ec;uintmax_t bytes=index<0?0:fs::file_size(fs::path(extendedWindowsPath(selected)),ec);if(ec)bytes=0;
 json gallery={{"revision",revision},{"count",paths.size()},{"selected",index},{"name",index<0?std::string():utf8(selected.filename().wstring())},{"width",imageW},{"height",imageH},{"bytes",bytes},{"all",galleryAllProjects},{"canAll",!store->workspaceScope.empty()},{"scanning",galleryActive},{"examined",galleryExamined.load()},{"warning",utf8(galleryWarning)},{"search",imageSearch?utf8(textOf(imageSearch)):std::string()},{"groups",std::move(groups)}};
 return {{"type","generate"},{"signedIn",!str(s,"api_key").empty()},{"scope",webPromptKey()},{"sectionsOpen",promptSectionsOpen()},{"tab",promptTab},{"tabs",std::move(tabs)},
  {"prompt",utf8(promptDocumentView(store->state,promptTab))},{"negative",str(store->state,"negative")},{"promptError",str(store->state,"_prompt_error")},
  {"profile",str(s,"workflow_profile","기존 SDXL")},{"profiles",webProfiles()},{"pixel",pixel},{"pixelWidth",str(s,"pixel_width","128")},{"pixelHeight",str(s,"pixel_height","128")},{"pixelSizes",webPixelSizes()},{"mode",str(s,"render_mode")},
  {"width",str(s,"width")},{"height",str(s,"height")},{"seed",str(s,"seed","-1")},{"count",str(s,"count","1")},{"hardcore",hardcore()},
  {"suggest",webSuggestions()},{"layout",{{"editor",customEditorWidth},{"gallery",galleryRatio},{"thumb",thumbnailSize},{"center",centerOpen}}},
  {"busy",bool(engine->busy)},{"cancelling",bool(engine->cancelling)},{"queued",queued},{"repair",repairActive},{"progress",progress},{"status",utf8(status)},{"notice",utf8(resetNotice)},{"gallery",std::move(gallery)}};}
void webEditPrompt(const std::wstring& value){
 bindPromptHistory();promptHistory.record(promptSnapshot(store->state));auto oldError=str(store->state,"_prompt_error");
 try{applyPromptEdit(store->state,sections.at(promptTab).first,value);if(!oldError.empty()&&status==wide(oldError))status.clear();}
 catch(const std::exception& error){status=wide(error.what());}
}
void webSetParam(const std::string& key,const std::string& value){
 auto digits=[](const std::string& text){return !text.empty()&&text.size()<=18&&std::all_of(text.begin(),text.end(),[](unsigned char c){return std::isdigit(c)!=0;});};
 auto listed=[&](const std::vector<std::string>& list){return std::find(list.begin(),list.end(),value)!=list.end();};
 if(key=="seed"){if(value!="-1"&&!digits(value)){status=L"시드는 -1 또는 0 이상의 정수여야 합니다.";return;}}
 else if(key=="count"){if(!digits(value)){status=L"장수는 숫자로 입력하세요.";return;}}
 else if(key=="workflow_profile"){if(!listed(webProfiles()))return;}
 else if(key=="pixel_width"||key=="pixel_height"){if(!listed(webPixelSizes()))return;}
 else if(key=="render_mode"){if(!listed({"빠르게","기본","고품질","사용자 지정"}))return;}
 else return;
 save();if(key=="workflow_profile")store->settings["_previous_workflow"]=str(store->settings,"workflow_profile");store->settings[key]=value;
 if(key=="seed"||key=="count")store->save();else modeChanged(key);
}
int webGalleryIndex(const json& c)const{if(c.value("revision",uint64_t(0))!=revision)return -1;int index=c.value("index",-1);return index>=0&&index<int(paths.size())?index:-1;}
void webGenerateCommand(const json& c){
 auto type=str(c,"type").substr(4);
 if(type=="prompt"||type=="negative"){if(str(c,"key")!=webPromptKey()+(type=="prompt"?"|"+std::to_string(promptTab):std::string()))return;auto value=wide(str(c,"value"));value.erase(std::remove(value.begin(),value.end(),L'\r'),value.end());if(type=="prompt")webEditPrompt(value);else store->state["negative"]=utf8(value);}
 else if(type=="suggest"){if(str(c,"key")!=webPromptKey()+"|"+std::to_string(promptTab))return;webSuggestText=wide(str(c,"value"));webSuggestSeq=c.value("seq",0);}
 else if(type=="tools"){webSuggestText.clear();save();promptToolsMenu();}
 else if(type=="layout")webSetLayout(c);
 else if(type=="sections")togglePromptSections();
 else if(type=="tab"){int tab=c.value("index",-1);if(tab<0||tab>=int(sections.size()))return;sync();promptTab=tab;}
 else if(type=="param")webSetParam(str(c,"key"),str(c,"value"));
 else if(type=="generate"){if(str(store->settings,"api_key").empty())accountSignIn();else enqueue();}
 else if(type=="stop"){if(repairActive)stopRepair();else engine->stop();}
 else if(type=="seedMenu")generationSeedMenu();
 else if(type=="select"){int index=webGalleryIndex(c);if(index<0)return;select(paths[index]);if(c.value("open",false))openSelected();else if(c.value("menu",false))imageContextMenu();}
 else if(type=="step"){if(paths.empty())return;auto it=std::find(paths.begin(),paths.end(),selected);int index=it==paths.end()?0:std::clamp(int(it-paths.begin())+(c.value("delta",0)<0?-1:1),0,int(paths.size())-1);select(paths[index]);}
 else if(type=="export")exportImage();else if(type=="folder")openGalleryFolder();else if(type=="download")downloadUrl();else if(type=="open")openSelected();else if(type=="delete")deleteGalleryImage();
 else if(type=="scope")setGalleryScope(c.value("all",false));
 else if(type=="search"){if(imageSearch)SetWindowTextW(imageSearch,wide(str(c,"value")).c_str());}
 else if(type=="mode3d")setPage(19);else if(type=="details")openSettings(1);else if(type=="classic")webSetClassic(true);
}
// 갤러리 이미지 요청(data/img, data/full)은 작업 스레드가 만든 뒤 응답한다.
bool webImageRequest(const std::wstring& path,const std::function<WebViewHost::Reply()>& take){
 bool thumb=path.rfind(L"data/img/",0)==0;if(!thumb&&path.rfind(L"data/full/",0)!=0)return false;
 unsigned long long rev=0;unsigned long long index=0;if(swscanf(path.c_str()+(thumb?9:10),L"%llu/%llu",&rev,&index)!=2||rev!=revision||index>=paths.size())return false;
 auto id=++webReplySerial;webReplies[id]=take();auto window=hwnd;webImages.add(id,paths[size_t(index)],thumb,[window]{PostMessageW(window,WEB_COMMAND,0,0);});return true;}
void webDeliverImages(){for(auto& result:webImages.take()){auto it=webReplies.find(result.id);if(it==webReplies.end())continue;auto reply=std::move(it->second);webReplies.erase(it);reply(result.bytes,result.mime);}}
