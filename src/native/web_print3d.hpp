// React 3D 화면(ui/)과 C++ 기능을 잇는 다리. App 클래스 본문 안에서 include 된다.
// 초기화에 실패하면 기존 네이티브 화면(print3d_ui.hpp)이 그대로 쓰인다.
static constexpr UINT WEB_COMMAND=WM_APP+97;
snuw::WebViewHost web;bool webCreated=false,webReady=false,webFailed=false,webShown=false;std::string webLast;std::deque<std::wstring> webCommands;unsigned webInputVersion=0;fs::path webInputSeen;
bool webActive()const{return webReady&&!webFailed;}
bool webAllowed=false,webFallback=false;WebImageWorker webImages;std::map<uint64_t,WebViewHost::Reply> webReplies;uint64_t webReplySerial=0;
static std::string webResource(int id){HRSRC found=FindResourceW(nullptr,MAKEINTRESOURCEW(id),RT_RCDATA);if(!found)return {};HGLOBAL data=LoadResource(nullptr,found);const char* bytes=data?static_cast<const char*>(LockResource(data)):nullptr;return bytes?std::string(bytes,SizeofResource(nullptr,found)):std::string();}
static fs::path webHome(){wchar_t local[MAX_PATH]{};DWORD n=GetEnvironmentVariableW(L"LOCALAPPDATA",local,MAX_PATH);if(!n||n>=MAX_PATH)throw std::runtime_error("LOCALAPPDATA");return fs::path(local)/L"SNUWCANVAS"/L"webview2";}
// The loader DLL ships inside the exe; it is rewritten whenever the file on disk differs.
static fs::path webLoader(){auto bytes=webResource(244);if(bytes.empty())throw std::runtime_error("WebView2 loader");auto folder=webHome()/L"loader";fs::create_directories(folder);auto file=folder/(L"WebView2Loader-"+std::to_wstring(bytes.size())+L".dll");std::error_code ec;std::string present;if(fs::exists(file,ec))present=readFile(file);if(present!=bytes)atomicWrite(file,bytes);return file;}
bool webAsset(const std::wstring& path,std::string& bytes,std::wstring& mime){try{
 if(path==L"index.html"){bytes=webResource(240);mime=L"text/html; charset=utf-8";}else if(path==L"app.js"){bytes=webResource(241);mime=L"text/javascript; charset=utf-8";}else if(path==L"app.css"){bytes=webResource(242);mime=L"text/css; charset=utf-8";}
 else{fs::path file;if(path==L"data/input")file=printInput;else if(path.rfind(L"data/thumb/",0)==0||path.rfind(L"data/model/",0)==0){auto id=utf8(path.substr(11));if(!printJobById(id))return false;file=printFolder(id)/(path[5]==L't'?L"input.png":L"model.glb");}
  if(file.empty())return false;bytes=readFile(fs::path(extendedWindowsPath(file)));auto ext=settingFold(file.extension().wstring());mime=ext==L".glb"?L"model/gltf-binary":ext==L".png"?L"image/png":ext==L".webp"?L"image/webp":L"image/jpeg";}
 return !bytes.empty();}catch(const std::exception&){return false;}}
void webStart(){webCreated=true;try{auto loader=webLoader();web.create(hwnd,loader.wstring(),(webHome()/L"profile").wstring(),
  [this](const std::wstring& path,std::string& bytes,std::wstring& mime){return webAsset(path,bytes,mime);},
  // Commands run from the window procedure so dialogs never open inside a WebView2 callback.
  [this](const std::wstring& message){webCommands.push_back(message);PostMessageW(hwnd,WEB_COMMAND,0,0);},
  [this](HRESULT){webFailed=true;webReady=false;printEnsureMesh();if(hwnd){PostMessageW(hwnd,WEB_COMMAND,0,0);InvalidateRect(hwnd,nullptr,FALSE);}},
  [this](const std::wstring& path,const std::function<WebViewHost::Reply()>& take){return webImageRequest(path,take);});}catch(const std::exception&){webFailed=true;PostMessageW(hwnd,WEB_COMMAND,0,0);}}
json webState(){json jobs=json::array();for(auto& j:printJobs){std::error_code ec;jobs.push_back({{"id",j.id},{"name",j.name},{"state",j.state},{"stageLabel",utf8(j.stageLabel)},{"progress",j.progress},{"seconds",int(j.seconds+.5f)},{"queue",j.queue},{"detail",j.detail},{"faces",j.faces},{"bytes",j.bytes},{"error",j.error},{"local",printLocal.count(j.id)>0},{"thumb",fs::exists(fs::path(extendedWindowsPath(printFolder(j.id)/L"input.png")),ec)}});}
 if(printInput!=webInputSeen){webInputSeen=printInput;webInputVersion++;}
 json input=nullptr;if(!printInput.empty())input={{"version",webInputVersion},{"name",utf8(printInput.filename().wstring())}};
 return {{"type","state"},{"signedIn",printSignedIn()},{"support",printSupport},{"serverNote",utf8(printServerNote)},{"note",utf8(printNote)},{"input",input},{"detail",printDetail()},{"faces",printFaces()},{"seedMode",str(store->settings,"print3d_seed_mode","random")=="fixed"?"fixed":"random"},{"seed",printSeed()},{"submitting",printSubmitting},{"refreshing",printRefreshing},{"selected",printSelected},{"jobs",std::move(jobs)}};}
// Called after painting and from the 80ms tick: places the view over the page and pushes state changes.
void webSync(){bool want=(page==19||webGenerate())&&!welcome&&!settingsOpen&&!accountPopover&&!webFailed&&hwnd&&IsWindowVisible(hwnd)&&!IsIconic(hwnd);
 if(want&&!webCreated)webStart();if(!webCreated||webFailed)want=false;
 if(want){RECT area{};GetClientRect(hwnd,&area);area.left=LONG((leftWidth+8)*dpi);web.setBounds(area);}
 bool show=want&&webReady;if(show!=webShown){webShown=show;auto style=GetWindowLongPtrW(hwnd,GWL_STYLE);SetWindowLongPtrW(hwnd,GWL_STYLE,show?style|WS_CLIPCHILDREN:style&~LONG_PTR(WS_CLIPCHILDREN));web.setVisible(show);if(!show)SetFocus(settingsOpen&&settingsSearch?settingsSearch:hwnd);InvalidateRect(hwnd,nullptr,FALSE);}
 if(show&&imageSearch&&IsWindowVisible(imageSearch))ShowWindow(imageSearch,SW_HIDE);
 if(show){try{auto state=(page==19?webState():webGenerateState()).dump(-1,' ',false,json::error_handler_t::replace);if(state!=webLast){web.post(wide(state));webLast=std::move(state);}}catch(const std::exception&){}}}
void webDropInput(const std::string& name,const std::string& data){DWORD size=0;if(data.empty()||data.size()>28u*1024*1024||!CryptStringToBinaryA(data.c_str(),DWORD(data.size()),CRYPT_STRING_BASE64,nullptr,&size,nullptr,nullptr))return;std::string bytes(size,'\0');if(!CryptStringToBinaryA(data.c_str(),DWORD(data.size()),CRYPT_STRING_BASE64,reinterpret_cast<BYTE*>(bytes.data()),&size,nullptr,nullptr))return;bytes.resize(size);
 auto file=fs::path(wide(name)).filename();auto ext=settingFold(file.extension().wstring());if(ext!=L".png"&&ext!=L".jpg"&&ext!=L".jpeg"&&ext!=L".webp"){printNote=L"PNG, JPG, WebP 이미지만 사용할 수 있습니다.";return;}auto folder=store->root/L"generated3d"/L"_input";fs::create_directories(fs::path(extendedWindowsPath(folder)));atomicWrite(folder/file,bytes);webInputSeen.clear();printSetInput(folder/file);}
void webCommand(const json& c){auto type=str(c,"type"),id=str(c,"id");bool known=!id.empty()&&printJobById(id);
 if(type=="ready"){webReady=true;webLast.clear();if(hwnd)InvalidateRect(hwnd,nullptr,FALSE);}
 else if(type.rfind("gen.",0)==0){if(webGenerate()&&!welcome&&!settingsOpen)webGenerateCommand(c);}
 else if(type=="chooseInput")printChooseInput();else if(type=="clearInput"){printInput.clear();printInputBitmap.Reset();}
 else if(type=="dropInput")webDropInput(str(c,"name"),str(c,"data"));
 else if(type=="set"){auto key=str(c,"key"),value=str(c,"value");if(key=="detail"||key=="faces")store->settings["print3d_"+key]=value;else if(key=="seedMode")store->settings["print3d_seed_mode"]=value=="fixed"?"fixed":"random";else if(key=="seed"){try{size_t end=0;long long v=std::stoll(value,&end);if(end==value.size()&&v>=0&&v<=2147483647LL)store->settings["print3d_seed"]=std::to_string(v);else printNote=L"시드는 0 이상의 정수여야 합니다.";}catch(const std::exception&){printNote=L"시드는 0 이상의 정수여야 합니다.";}}webLast.clear();}
 else if(type=="submit")printSubmit();else if(type=="refresh")printRefresh(true);
 else if(type=="select"&&known)printSelect(id);else if(type=="cancel"&&known)printAction(id,"cancel");
 else if(type=="delete"&&known){if(MessageBoxW(hwnd,L"이 3D 모델과 서버 사본을 삭제할까요?\n되돌릴 수 없습니다.",L"3D 모델 삭제",MB_YESNO|MB_ICONWARNING|MB_DEFBUTTON2)==IDYES)printAction(id,"delete");}
 else if(type=="save"&&known)printSaveGlb(id);else if(type=="openFolder"&&known){std::error_code ec;auto folder=printFolder(id);if(fs::exists(folder,ec))openPath(folder.wstring());}
 else if(type=="mode2d")setPage(0);else if(type=="settings")toggleSettings();}
void webDrain(){if(webFailed&&!webFallback){webFallback=true;webReplies.clear();if(page==0&&!positive&&!welcome)rebuild(false);}
 while(!webCommands.empty()){auto message=std::move(webCommands.front());webCommands.pop_front();try{webCommand(json::parse(utf8(message)));}catch(const std::exception& e){if(page==0)error(e);else printNote=wide(userError(e.what()));}}webDeliverImages();webSync();}
