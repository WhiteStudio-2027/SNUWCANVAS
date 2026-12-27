#pragma once
namespace snuw{
// React 3D 화면 통합 시험: 화면 버튼으로 개발용 서버에 작업을 보내고 GPU 뷰어가 열리는지 확인한다.
// --web-ui-test <폴더> <서버 주소> [미리보기에 쓸 GLB]
inline int webUiTest(const fs::path& folder,const std::string& api,const fs::path& sample){try{
 LoadLibraryW(L"Msftedit.dll");INITCOMMONCONTROLSEX controls{sizeof controls,ICC_STANDARD_CLASSES};InitCommonControlsEx(&controls);fs::create_directories(folder);CoInitializeEx(nullptr,COINIT_APARTMENTTHREADED);
 auto store=std::make_shared<Store>(folder/"state");store->load();store->useWorkspace(std::string(64,'c'));store->settings.update({{"api",api},{"api_key","print3d-test-key"},{"auto_update",false},{"print3d_detail","512"},{"print3d_faces","6000"}});App app(store);
 // 참조 이미지 비트맵을 만들 수 있게 그리기 대상을 준비한다
 Com<IWICBitmap> surface;check(app.renderer.wic->CreateBitmap(64,64,GUID_WICPixelFormat32bppPBGRA,WICBitmapCacheOnLoad,&surface),"bitmap");Com<ID2D1RenderTarget> rt;check(app.renderer.factory->CreateWicBitmapRenderTarget(surface.Get(),D2D1::RenderTargetProperties(),&rt),"target");app.renderer.target=rt;app.renderer.brush.Reset();rt->CreateSolidColorBrush(color(0xffffff),&app.renderer.brush);
 auto window=CreateWindowExW(WS_EX_TOOLWINDOW|WS_EX_NOACTIVATE,L"STATIC",L"",WS_POPUP,-4000,-4000,1500,860,nullptr,nullptr,GetModuleHandle(nullptr),nullptr);ShowWindow(window,SW_SHOWNOACTIVATE);app.hwnd=window;app.page=19;app.dpi=1;app.welcome=false;app.width=1500;app.height=860;
 auto pump=[&](const std::function<bool()>& done,int seconds,const char* what){ULONGLONG end=GetTickCount64()+ULONGLONG(seconds)*1000,next=0;while(GetTickCount64()<end){MSG m;while(PeekMessageW(&m,nullptr,0,0,PM_REMOVE)){TranslateMessage(&m);DispatchMessageW(&m);}if(GetTickCount64()>=next){next=GetTickCount64()+80;app.webDrain();app.drainSyncQueue();app.tick();app.print3dTick();app.webSync();}if(app.webFailed)throw std::runtime_error("WebView2 failed to start");if(done())return;Sleep(5);}throw std::runtime_error(std::string("timeout: ")+what+" note="+utf8(app.printNote));};
 auto script=[&](const std::wstring& code){bool finished=false;std::wstring result;app.web.execute(code,[&](const std::wstring& r){result=r;finished=true;});pump([&]{return finished;},10,"script");return result;};
 auto shot=[&](const wchar_t* name){bool finished=false;HRESULT code=E_FAIL;app.web.capture((folder/name).wstring(),[&](HRESULT r){code=r;finished=true;});pump([&]{return finished;},20,"capture");check(code,"capture");};
 pump([&]{return app.webActive()&&app.webShown;},30,"page ready");
 pump([&]{return script(L"!!document.querySelector('.drop')")==L"true";},20,"form");
 // 끌어 놓기와 같은 경로로 참조 이미지를 넣는다 (페이지에서 PNG 생성)
 script(L"(()=>{const c=document.createElement('canvas');c.width=240;c.height=320;const g=c.getContext('2d');g.fillStyle='#6aa0d8';g.beginPath();g.ellipse(120,160,90,130,0,0,7);g.fill();chrome.webview.postMessage({type:'dropInput',name:'ref.png',data:c.toDataURL().split(',')[1]})})()");
 pump([&]{return script(L"(()=>{const i=document.querySelector('.drop img');return !!i&&i.naturalWidth===240})()")==L"true";},20,"reference image");
 script(L"document.querySelector('.primary').click()");
 pump([&]{return !app.printJobs.empty()&&app.printJobs.front().state=="done"&&app.printLocal.count(app.printJobs.front().id);},60,"job done");
 if(!sample.empty())fs::copy_file(sample,app.printFolder(app.printSelected)/L"model.glb",fs::copy_options::overwrite_existing);
 pump([&]{return script(L"!!document.querySelector('.viewer-bar')")==L"true";},30,"viewer");
 auto info=script(L"document.querySelector('.viewer-bar span').textContent");for(int i=0;i<25;i++){bool waited=false;ULONGLONG until=GetTickCount64()+40;pump([&]{waited=GetTickCount64()>=until;return waited;},2,"settle");}
 shot(L"web-3d.png");
 // 화면 전환: 2D 로 돌아가면 웹 화면이 숨는다
 app.web.execute(L"document.querySelector('.segment button').click()",[](const std::wstring&){});pump([&]{return app.page==0&&!app.webShown;},10,"back to 2D");
 // 이미지 생성 화면: 웹 화면에서 프롬프트 편집, 생성 요청, 갤러리 선택
 app.webAllowed=true;app.rebuild(false);
 pump([&]{return app.webShown&&script(L"!!document.querySelector('.prompt.main textarea')")==L"true";},20,"generate screen");
 if(app.positive||app.negative)throw std::runtime_error("native editors exist under the web screen");
 auto type=[&](const wchar_t* selector,const wchar_t* text){script(L"(()=>{const t=document.querySelector('"+std::wstring(selector)+L"');t.focus();Object.getOwnPropertyDescriptor(HTMLTextAreaElement.prototype,'value').set.call(t,'"+text+L"');t.dispatchEvent(new Event('input',{bubbles:true}))})()");};
 type(L".prompt.main textarea",L"1girl, web prompt");type(L".prompt.negative textarea",L"web negative");
 pump([&]{return str(app.store->state["drafts"],"prompt")=="1girl, web prompt"&&str(app.store->state,"negative")=="web negative";},10,"prompt edit");
 script(L"document.querySelector('.primary').click()");
 std::string sent;ULONGLONG nextPoll=0;pump([&]{if(GetTickCount64()<nextPoll)return false;nextPoll=GetTickCount64()+200;sent=request("GET",joinUrl(api,"/test/last-job"),"print3d-test-key").data;return sent.find("1girl, web prompt")!=std::string::npos&&sent.find("web negative")!=std::string::npos;},30,"generation request");
 pump([&]{return !app.engine->busy;},30,"generation end");
 auto cfg=app.store->settings;cfg["channel_id"]=app.store->active;auto output=outputDirectory(cfg);fs::create_directories(output);auto picture=readFile(app.store->root/"generated3d"/"_input"/"ref.png");
 for(auto name:{L"web_a.png",L"web_b.png",L"web_c.png"}){saveImage(output/name,picture);registerLocalImage(cfg,output/name);}
 app.scan();
 pump([&]{return app.paths.size()==3&&script(L"(()=>{const a=[...document.querySelectorAll('.grid img')];return a.length===3&&a.every(i=>i.naturalWidth>0)})()")==L"true";},30,"thumbnails");
 script(L"document.querySelectorAll('.grid img')[1].click()");
 pump([&]{return app.selected==app.paths[1]&&script(L"(()=>{const i=document.querySelector('.picture img');return !!i&&i.naturalWidth===240&&document.querySelectorAll('.grid img')[1].className==='on'})()")==L"true";},20,"gallery selection");
 for(int i=0;i<25;i++){bool waited=false;ULONGLONG until=GetTickCount64()+40;pump([&]{waited=GetTickCount64()>=until;return waited;},2,"settle");}
 shot(L"web-generate.png");
 auto click=[&](const std::wstring& expression){app.web.execute(expression+L".click()",[](const std::wstring&){});};
 // 지칭어 자동완성: 서버 대신 이름 목록을 직접 넣는다
 app.accountProfile={{"role","develop"}};app.entityNames=json::array({{{"id",std::string(32,'a')},{"name","Alice"}}});app.entityLoaded=true;app.entityCacheScope=app.entityScope();app.entityRefreshAt=GetTickCount64()+600000;
 type(L".prompt.main textarea",L"1girl, $Al");script(L"(()=>{const t=document.querySelector('.prompt.main textarea');t.setSelectionRange(t.value.length,t.value.length);t.click()})()");
 pump([&]{return script(L"document.querySelector('.suggest button')?.textContent")==L"\"Alice\"";},10,"suggestion");
 click(L"document.querySelector('.suggest button')");
 pump([&]{return str(app.store->state["drafts"],"prompt")=="1girl, $Alice$"&&script(L"!document.querySelector('.suggest')")==L"true";},10,"suggestion accepted");
 // 태그 가중치 버튼과 입력 도구용 프롬프트 반영
 script(L"(()=>{const t=document.querySelector('.prompt.main textarea');t.focus();t.setSelectionRange(2,2)})()");
 click(L"document.querySelectorAll('.prompt-head button')[1]");
 pump([&]{return str(app.store->state["drafts"],"prompt")=="(1girl:1.1), $Alice$";},10,"tag weight");
 script(L"document.activeElement.blur()");app.webPutPrompt(L"1girl, web prompt",false);
 pump([&]{return script(L"document.querySelector('.prompt.main textarea').value")==L"\"1girl, web prompt\"";},10,"tool prompt");
 // 배치: 접기, 펼치기, 분할선, 썸네일 크기
 click(L"[...document.querySelectorAll('button')].find(b=>b.textContent==='접기')");
 pump([&]{return !app.centerOpen&&script(L"!document.querySelector('.composer')&&!!document.querySelector('.expand')")==L"true";},10,"collapse");
 click(L"document.querySelector('.expand')");
 pump([&]{return app.centerOpen&&script(L"!!document.querySelector('.composer')")==L"true";},10,"expand");
 app.web.execute(L"chrome.webview.postMessage({type:'gen.layout',editor:380,gallery:0.4,thumb:120})",[](const std::wstring&){});
 pump([&]{return app.customEditorWidth==380&&app.thumbnailSize==120&&script(L"Math.round(document.querySelector('.composer').getBoundingClientRect().width)")==L"380";},10,"layout");
 // 기존 화면으로 바꾸면 네이티브 입력란에 같은 내용이 보인다
 app.web.execute(L"[...document.querySelectorAll('button')].find(b=>b.textContent==='기존 화면').click()",[](const std::wstring&){});
 pump([&]{return app.positive&&!app.webShown;},10,"classic screen");
 if(normalizedText(app.positive)!="1girl, web prompt")throw std::runtime_error("classic editor lost the prompt");
 app.engine->stop();
 atomicWrite(folder/"web-ui.json",json{{"ok",true},{"viewer",utf8(info)}}.dump(2));app.web.close();app.waitForSyncWorkers();DestroyWindow(window);return 0;
 }catch(const std::exception& e){atomicWrite(folder/"web-ui.json",json{{"ok",false},{"error",e.what()}}.dump(2));return 1;}}
}
