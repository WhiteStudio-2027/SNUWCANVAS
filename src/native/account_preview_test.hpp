#pragma once
namespace snuw {
// 프로필 화면을 이미지 파일로 그려 레이아웃을 눈으로 확인하기 위한 도구 (--account-preview <폴더>)
inline int accountPreview(const fs::path& folder){try{
 LoadLibraryW(L"Msftedit.dll");INITCOMMONCONTROLSEX controls{sizeof controls,ICC_STANDARD_CLASSES};InitCommonControlsEx(&controls);fs::create_directories(folder);
 auto store=std::make_shared<Store>(folder/"state");store->load();store->useWorkspace(std::string(64,'a'));App app(store);
 auto parent=CreateWindowExW(0,L"STATIC",L"",0,0,0,1000,900,nullptr,nullptr,GetModuleHandle(nullptr),nullptr);app.hwnd=parent;app.page=13;app.dpi=1;app.hardcore();
 app.accountProfile={{"account_id","owner"},{"nickname","admin"},{"email","user@example.com"},{"role","develop"},{"bio","admin"},{"profile_version",std::string(64,'0')},{"profile_media_supported",true}};
 for(int scene=0;scene<3;scene++){
  float W=scene==2?360.f:720.f,H=scene==2?760.f:860.f;app.width=W+40;app.height=H;bool hard=false;app.renderer.hardcore=hard;
  Com<IWICBitmap> bitmap;check(app.renderer.wic->CreateBitmap(UINT(W+40),UINT(H),GUID_WICPixelFormat32bppPBGRA,WICBitmapCacheOnLoad,&bitmap),"bitmap");
  Com<ID2D1RenderTarget> target;check(app.renderer.factory->CreateWicBitmapRenderTarget(bitmap.Get(),D2D1::RenderTargetProperties(),&target),"wic target");app.renderer.target=target;app.renderer.brush.Reset();app.renderer.target->CreateSolidColorBrush(color(0xffffff),&app.renderer.brush);app.renderer.formats.clear();
  app.accountMediaBitmaps[0].Reset();app.accountMediaBitmaps[1].Reset();
  if(scene!=1){std::vector<BYTE> banner(1280*320*4),avatar(384*384*4);for(int y=0;y<320;y++)for(int x=0;x<1280;x++){auto* p=&banner[(size_t(y)*1280+x)*4];p[0]=BYTE(180-y/4);p[1]=BYTE(110+x/20);p[2]=BYTE(90+y/3);p[3]=255;}for(int y=0;y<384;y++)for(int x=0;x<384;x++){auto* p=&avatar[(size_t(y)*384+x)*4];p[0]=BYTE(90+x/4);p[1]=BYTE(160);p[2]=BYTE(220-y/4);p[3]=255;}app.accountMediaBitmaps[1]=app.renderer.pixels(1280,320,banner);app.accountMediaBitmaps[0]=app.renderer.pixels(384,384,avatar);}
  app.accountMediaMessage=scene==1?L"":L"";Rect c{20,14,W,H-28};app.buttons.clear();
  app.renderer.target->BeginDraw();app.renderer.target->Clear(color(0x1b1b1c));app.label(L"내 계정",{60,26,300,36},true,0xf2f2f4,18);app.accountPage(c);check(app.renderer.target->EndDraw(),"draw");
  Com<IWICStream> stream;app.renderer.wic->CreateStream(&stream);check(stream->InitializeFromFilename((folder/("account-preview-"+std::to_string(scene)+".png")).wstring().c_str(),GENERIC_WRITE),"stream");
  Com<IWICBitmapEncoder> encoder;app.renderer.wic->CreateEncoder(GUID_ContainerFormatPng,nullptr,&encoder);encoder->Initialize(stream.Get(),WICBitmapEncoderNoCache);Com<IWICBitmapFrameEncode> frame;Com<IPropertyBag2> props;encoder->CreateNewFrame(&frame,&props);frame->Initialize(props.Get());frame->SetSize(UINT(W+40),UINT(H));WICPixelFormatGUID format=GUID_WICPixelFormat32bppBGRA;frame->SetPixelFormat(&format);frame->WriteSource(bitmap.Get(),nullptr);frame->Commit();encoder->Commit();
 }
 return 0;}catch(const std::exception& e){atomicWrite(folder/"account-preview-error.txt",e.what());return 1;}}
// 아주 큰 사진을 압축 경로로 줄일 수 있는지 확인한다 (--account-photo-test <폴더>)
inline int accountPhotoTest(const fs::path& folder){try{
 LoadLibraryW(L"Msftedit.dll");fs::create_directories(folder);auto store=std::make_shared<Store>(folder/"state");store->load();store->useWorkspace(std::string(64,'a'));App app(store);
 const UINT W=5000,H=3500;std::vector<BYTE> pixels(size_t(W)*H*4);uint32_t seed=12345;for(size_t i=0;i<pixels.size();i+=4){seed=seed*1664525u+1013904223u;pixels[i]=BYTE(seed>>8);pixels[i+1]=BYTE(seed>>16);pixels[i+2]=BYTE(seed>>24);pixels[i+3]=255;}
 Com<IWICImagingFactory> wic;check(CoCreateInstance(CLSID_WICImagingFactory,nullptr,CLSCTX_INPROC_SERVER,IID_PPV_ARGS(&wic)),"wic");Com<IWICBitmap> bitmap;check(wic->CreateBitmapFromMemory(W,H,GUID_WICPixelFormat32bppBGRA,W*4,UINT(pixels.size()),pixels.data(),&bitmap),"bitmap");
 auto big=folder/"big.png";{Com<IWICStream> stream;wic->CreateStream(&stream);check(stream->InitializeFromFilename(big.wstring().c_str(),GENERIC_WRITE),"stream");Com<IWICBitmapEncoder> encoder;wic->CreateEncoder(GUID_ContainerFormatPng,nullptr,&encoder);encoder->Initialize(stream.Get(),WICBitmapEncoderNoCache);Com<IWICBitmapFrameEncode> frame;Com<IPropertyBag2> props;encoder->CreateNewFrame(&frame,&props);frame->Initialize(props.Get());frame->SetSize(W,H);WICPixelFormatGUID format=GUID_WICPixelFormat32bppBGRA;frame->SetPixelFormat(&format);frame->WriteSource(bitmap.Get(),nullptr);frame->Commit();encoder->Commit();}
 auto original=fs::file_size(big);UINT w=0,h=0;if(!app.photoDimensions(big,w,h)||w!=W||h!=H)throw std::runtime_error("dimensions not read");
 auto small=folder/"small.jpg";if(!app.compressAccountPhoto(big,small,4096,.9f))throw std::runtime_error("compression failed");
 auto packed=fs::file_size(small);UINT sw=0,sh=0;if(!app.photoDimensions(small,sw,sh)||std::max(sw,sh)>4096||sw<16)throw std::runtime_error("compressed dimensions wrong");
 if(packed>=original||packed>App::accountPhotoLimit)throw std::runtime_error("compressed file not smaller than limit");
 atomicWrite(folder/"photo-result.json",json{{"ok",true},{"original",original},{"compressed",packed},{"width",sw},{"height",sh}}.dump(2));return 0;
 }catch(const std::exception& e){atomicWrite(folder/"photo-result.json",json{{"ok",false},{"error",e.what()}}.dump(2));return 1;}}
// 3D 모드 화면을 이미지로 그려 레이아웃을 확인한다 (--print3d-preview <폴더>)
inline int print3dPreview(const fs::path& folder){try{
 LoadLibraryW(L"Msftedit.dll");INITCOMMONCONTROLSEX controls{sizeof controls,ICC_STANDARD_CLASSES};InitCommonControlsEx(&controls);fs::create_directories(folder);
 auto store=std::make_shared<Store>(folder/"state");store->load();store->useWorkspace(std::string(64,'a'));store->settings["api_key"]="preview";App app(store);
 auto parent=CreateWindowExW(0,L"STATIC",L"",0,0,0,1000,900,nullptr,nullptr,GetModuleHandle(nullptr),nullptr);app.hwnd=parent;app.page=19;app.dpi=1;app.welcome=false;app.width=1500;app.height=860;app.rightWidth=560;
 Com<IWICBitmap> bitmap;check(app.renderer.wic->CreateBitmap(1500,860,GUID_WICPixelFormat32bppPBGRA,WICBitmapCacheOnLoad,&bitmap),"bitmap");Com<ID2D1RenderTarget> target;check(app.renderer.factory->CreateWicBitmapRenderTarget(bitmap.Get(),D2D1::RenderTargetProperties(),&target),"target");app.renderer.target=target;app.renderer.brush.Reset();app.renderer.target->CreateSolidColorBrush(color(0xffffff),&app.renderer.brush);app.renderer.formats.clear();
 std::vector<BYTE> img(300*400*4);for(int y=0;y<400;y++)for(int x=0;x<300;x++){auto* q=&img[(size_t(y)*300+x)*4];q[0]=BYTE(120+y/5);q[1]=BYTE(160+x/6);q[2]=BYTE(220-y/6);q[3]=255;}
 app.printInputBitmap=app.renderer.pixels(300,400,img);app.printInput=L"C:/x/ref.png";app.printSupport=1;
 auto mesh=std::make_shared<Mesh3D>();const int NU=64,NV=40;for(int v=0;v<=NV;v++)for(int u=0;u<=NU;u++){float a=float(u)/NU*6.2831853f,b=float(v)/NV*3.1415926f;float r=1.f+.25f*std::sin(a*5)*std::sin(b*4);float x=r*std::sin(b)*std::cos(a),y=r*std::cos(b),z=r*std::sin(b)*std::sin(a);mesh->pos.insert(mesh->pos.end(),{x,y,z});mesh->nrm.insert(mesh->nrm.end(),{x,y,z});mesh->col.insert(mesh->col.end(),{uint8_t(120+x*60),uint8_t(160+y*60),uint8_t(200+z*40),255});}
 for(int v=0;v<NV;v++)for(int u=0;u<NU;u++){uint32_t a=v*(NU+1)+u,b=a+1,c=a+NU+1,d=c+1;mesh->idx.insert(mesh->idx.end(),{a,c,b,b,c,d});}
 for(int a=0;a<3;a++){mesh->lo[a]=-1.3f;mesh->hi[a]=1.3f;}app.printMesh=mesh;
 auto make=[&](const char* id,const char* state,const char* name,const wchar_t* label,float progress,float seconds,bool model){App::PrintJob j;j.id=id;j.state=state;j.name=name;j.stageLabel=label;j.progress=progress;j.seconds=seconds;j.hasModel=model;j.bytes=model?8400000:0;j.detail=1024;j.faces=100000;return j;};
 app.printJobs={make("a1","running","캐릭터 정면",L"형태 생성",42,96,false),make("a2","queued","의자 스케치",L"대기 중",0,0,false),make("a3","done","로봇 레퍼런스",L"완료",100,229,true),make("a4","error","실패 예시",L"",0,0,false)};app.printJobs[1].queue=1;app.printJobs[3].error="서버가 작업을 처리하지 못했습니다";
 app.printLocal.insert("a3");app.printSelected="a3";app.printMeshJob="a3";app.printNote=L"작업을 등록했습니다.";
 app.buttons.clear();app.renderer.target->BeginDraw();app.renderer.target->Clear(color(0x111112));Rect c=app.center();app.renderer.box({c.x-3,8,c.w+6,860-16},0x1b1b1c,0x303033,10);app.print3dPage(c);app.print3dRight();check(app.renderer.target->EndDraw(),"draw");
 Com<IWICStream> stream;app.renderer.wic->CreateStream(&stream);check(stream->InitializeFromFilename((folder/"print3d-preview.png").wstring().c_str(),GENERIC_WRITE),"stream");Com<IWICBitmapEncoder> encoder;app.renderer.wic->CreateEncoder(GUID_ContainerFormatPng,nullptr,&encoder);encoder->Initialize(stream.Get(),WICBitmapEncoderNoCache);Com<IWICBitmapFrameEncode> frame;Com<IPropertyBag2> props;encoder->CreateNewFrame(&frame,&props);frame->Initialize(props.Get());frame->SetSize(1500,860);WICPixelFormatGUID format=GUID_WICPixelFormat32bppBGRA;frame->SetPixelFormat(&format);frame->WriteSource(bitmap.Get(),nullptr);frame->Commit();encoder->Commit();return 0;
 }catch(const std::exception& e){atomicWrite(folder/"print3d-preview-error.txt",e.what());return 1;}}
// 3D 모드 통합 시험: 개발용 서버에 이미지를 보내고, 완료된 GLB 를 받아 메시로 읽는다 (--print3d-e2e-test <폴더> <서버 주소>)
inline int print3dE2eTest(const fs::path& folder,const std::string& api){try{
 LoadLibraryW(L"Msftedit.dll");INITCOMMONCONTROLSEX controls{sizeof controls,ICC_STANDARD_CLASSES};InitCommonControlsEx(&controls);fs::create_directories(folder);CoInitializeEx(nullptr,COINIT_APARTMENTTHREADED);
 auto store=std::make_shared<Store>(folder/"state");store->load();store->useWorkspace(std::string(64,'b'));store->settings.update({{"api",api},{"api_key","print3d-test-key"},{"auto_update",false},{"print3d_detail","512"},{"print3d_faces","6000"}});App app(store);
 auto parent=CreateWindowExW(0,L"STATIC",L"",0,0,0,1000,900,nullptr,nullptr,GetModuleHandle(nullptr),nullptr);app.hwnd=parent;app.page=19;app.dpi=1;app.welcome=false;app.width=1500;app.height=860;
 Com<IWICBitmap> target;check(app.renderer.wic->CreateBitmap(64,64,GUID_WICPixelFormat32bppPBGRA,WICBitmapCacheOnLoad,&target),"bitmap");Com<ID2D1RenderTarget> rt;check(app.renderer.factory->CreateWicBitmapRenderTarget(target.Get(),D2D1::RenderTargetProperties(),&rt),"target");app.renderer.target=rt;app.renderer.brush.Reset();app.renderer.target->CreateSolidColorBrush(color(0xffffff),&app.renderer.brush);
 // 참조 이미지 만들기
 const UINT W=240,H=320;std::vector<BYTE> pixels(size_t(W)*H*4);for(UINT y=0;y<H;y++)for(UINT x=0;x<W;x++){auto* q=&pixels[(size_t(y)*W+x)*4];bool inside=(x-120.0)*(x-120.0)/(90.0*90.0)+(y-160.0)*(y-160.0)/(130.0*130.0)<1;q[0]=inside?BYTE(80+y/3):0;q[1]=inside?BYTE(150+x/4):0;q[2]=inside?BYTE(210):0;q[3]=inside?255:0;}
 Com<IWICImagingFactory> wic;check(CoCreateInstance(CLSID_WICImagingFactory,nullptr,CLSCTX_INPROC_SERVER,IID_PPV_ARGS(&wic)),"wic");Com<IWICBitmap> source;check(wic->CreateBitmapFromMemory(W,H,GUID_WICPixelFormat32bppBGRA,W*4,UINT(pixels.size()),pixels.data(),&source),"source");
 auto input=folder/"ref.png";{Com<IWICStream> stream;wic->CreateStream(&stream);check(stream->InitializeFromFilename(input.wstring().c_str(),GENERIC_WRITE),"stream");Com<IWICBitmapEncoder> encoder;wic->CreateEncoder(GUID_ContainerFormatPng,nullptr,&encoder);encoder->Initialize(stream.Get(),WICBitmapEncoderNoCache);Com<IWICBitmapFrameEncode> frame;Com<IPropertyBag2> props;encoder->CreateNewFrame(&frame,&props);frame->Initialize(props.Get());frame->SetSize(W,H);WICPixelFormatGUID format=GUID_WICPixelFormat32bppBGRA;frame->SetPixelFormat(&format);frame->WriteSource(source.Get(),nullptr);frame->Commit();encoder->Commit();}
 app.printSetInput(input);if(!app.printInputBitmap)throw std::runtime_error("input image not accepted: "+utf8(app.printNote));
 auto pump=[&](const std::function<bool()>& done,int seconds,const char* what){for(int i=0;i<seconds*50;i++){app.drainSyncQueue();app.printRefresh(true);if(done())return;Sleep(20);}throw std::runtime_error(std::string("timeout: ")+what+" note="+utf8(app.printNote));};
 app.printSubmit();pump([&]{return !app.printSubmitting&&!app.printJobs.empty();},20,"submit");
 auto id=app.printJobs.front().id;if(app.printSelected!=id)throw std::runtime_error("new job not selected");
 pump([&]{auto* j=app.printJobById(id);return j&&j->state=="done"&&app.printLocal.count(id)&&app.printMesh&&app.printMeshJob==id;},60,"done+mesh");
 auto* job=app.printJobById(id);if(!job||!job->hasModel||job->bytes<=0||job->detail!=512||job->faces!=6000)throw std::runtime_error("job fields wrong");
 if(app.printMesh->triangles()==0||app.printMesh->triangles()>6000)throw std::runtime_error("mesh triangle count out of range: "+std::to_string(app.printMesh->triangles()));
 if(!fs::exists(app.printFolder(id)/L"model.glb")||!fs::exists(app.printFolder(id)/L"input.png"))throw std::runtime_error("local files missing");
 std::vector<uint8_t> shot;renderMesh(*app.printMesh,.6f,.3f,1.f,128,128,shot);size_t covered=0;for(size_t i=3;i<shot.size();i+=4)if(shot[i])covered++;if(covered<500)throw std::runtime_error("preview empty");
 // 두 번째 작업을 올린 뒤 취소한다
 app.printSubmit();pump([&]{return !app.printSubmitting&&app.printJobs.size()==2;},20,"second submit");auto second=app.printJobs.front().id;app.printAction(second,"cancel");
 pump([&]{auto* j=app.printJobById(second);return j&&(j->state=="cancelled"||j->state=="done");},30,"cancel settles");
 // 삭제
 app.printAction(id,"delete");pump([&]{return !app.printJobById(id);},20,"delete");if(fs::exists(app.printFolder(id)))throw std::runtime_error("local folder remains after delete");
 atomicWrite(folder/"print3d-e2e.json",json{{"ok",true},{"triangles",0},{"covered",covered}}.dump(2));app.waitForSyncWorkers();return 0;
 }catch(const std::exception& e){atomicWrite(folder/"print3d-e2e.json",json{{"ok",false},{"error",e.what()}}.dump(2));return 1;}}
// 시작 화면(파노라마)을 그림으로 저장하고, 로그인 입력칸이 비활성 상태에서 글자가 겹치지 않는지 확인한다 (--welcome-preview <폴더>)
inline int welcomePreview(const fs::path& folder){try{
 LoadLibraryW(L"Msftedit.dll");INITCOMMONCONTROLSEX controls{sizeof controls,ICC_STANDARD_CLASSES};InitCommonControlsEx(&controls);fs::create_directories(folder);
 auto store=std::make_shared<Store>(folder/"state");store->load();App app(store);app.welcome=true;app.dpi=1;app.width=1500;app.height=860;
 Com<IWICBitmap> bitmap;check(app.renderer.wic->CreateBitmap(1500,860,GUID_WICPixelFormat32bppPBGRA,WICBitmapCacheOnLoad,&bitmap),"bitmap");Com<ID2D1RenderTarget> target;check(app.renderer.factory->CreateWicBitmapRenderTarget(bitmap.Get(),D2D1::RenderTargetProperties(),&target),"target");app.renderer.target=target;app.renderer.brush.Reset();app.renderer.target->CreateSolidColorBrush(color(0xffffff),&app.renderer.brush);app.renderer.formats.clear();
 for(int frame=0;frame<14;frame++){app.buttons.clear();app.renderer.target->BeginDraw();app.renderer.target->Clear(color(0x111112));app.paintWelcome();check(app.renderer.target->EndDraw(),"draw");}
 if(app.welcomePanorama.size()<2)throw std::runtime_error("panorama not loaded");if(!app.welcomeOffsetSeeded)throw std::runtime_error("start position not randomized");
 Com<IWICStream> stream;app.renderer.wic->CreateStream(&stream);check(stream->InitializeFromFilename((folder/"welcome.png").wstring().c_str(),GENERIC_WRITE),"stream");Com<IWICBitmapEncoder> encoder;app.renderer.wic->CreateEncoder(GUID_ContainerFormatPng,nullptr,&encoder);encoder->Initialize(stream.Get(),WICBitmapEncoderNoCache);Com<IWICBitmapFrameEncode> frame;Com<IPropertyBag2> props;encoder->CreateNewFrame(&frame,&props);frame->Initialize(props.Get());frame->SetSize(1500,860);WICPixelFormatGUID format=GUID_WICPixelFormat32bppBGRA;frame->SetPixelFormat(&format);frame->WriteSource(bitmap.Get(),nullptr);frame->Commit();encoder->Commit();
 // 비활성 입력칸 겹침: 같은 자리에 두 번 그린 결과가 새로 그린 결과와 같아야 한다.
 WNDCLASSW klass{};klass.hInstance=GetModuleHandle(nullptr);klass.lpszClassName=L"SnuwLoginGhostTest";klass.lpfnWndProc=AccountDialog::proc;RegisterClassW(&klass);AccountDialog dialog;dialog.base="http://localhost:8000";dialog.root=folder;HWND window=CreateWindowExW(0,klass.lpszClassName,L"",WS_POPUP,0,0,500,680,nullptr,nullptr,klass.hInstance,&dialog);if(!window)throw std::runtime_error("dialog");
 RECT size;GetClientRect(dialog.email,&size);auto screen=GetDC(window);auto render=[&](bool twice){auto memory=CreateCompatibleDC(screen);BITMAPINFO info{};info.bmiHeader={sizeof(BITMAPINFOHEADER),size.right,-size.bottom,1,32,BI_RGB};void* bits=nullptr;auto dib=CreateDIBSection(screen,&info,DIB_RGB_COLORS,&bits,nullptr,0);auto old=SelectObject(memory,dib);
  EnableWindow(dialog.email,FALSE);if(twice){SetWindowTextW(dialog.email,L"WWWWWWWWWWWWWWWW");SendMessageW(dialog.email,WM_PRINT,(WPARAM)memory,PRF_CLIENT|PRF_ERASEBKGND);}SetWindowTextW(dialog.email,L"admin");SendMessageW(dialog.email,WM_PRINT,(WPARAM)memory,PRF_CLIENT|PRF_ERASEBKGND);GdiFlush();std::vector<BYTE> out((BYTE*)bits,(BYTE*)bits+size_t(size.right)*size.bottom*4);SelectObject(memory,old);DeleteObject(dib);DeleteDC(memory);return out;};
 bool clean=render(true)==render(false);ReleaseDC(window,screen);DestroyWindow(window);if(!clean)throw std::runtime_error("disabled login field stacks old text");
 atomicWrite(folder/"welcome-result.json",json{{"ok",true},{"images",app.welcomePanorama.size()},{"login_field_clean",true}}.dump(2));return 0;
 }catch(const std::exception& e){atomicWrite(folder/"welcome-result.json",json{{"ok",false},{"error",e.what()}}.dump(2));return 1;}}
// GLB 파일을 네 방향에서 그려 PNG 로 저장한다 (--glb-render <glb> <png>)
inline int glbRender(const fs::path& model,const fs::path& out){try{
 CoInitializeEx(nullptr,COINIT_APARTMENTTHREADED);Mesh3D mesh;std::string error;if(!loadGlb(readFile(model),mesh,error))throw std::runtime_error(error);
 const int S=420;std::vector<uint8_t> sheet(size_t(S)*4*S*4,0);for(int v=0;v<4;v++){std::vector<uint8_t> px;renderMesh(mesh,float(v)*1.5707963f,.15f,1.f,S,S,px);for(int y=0;y<S;y++)for(int x=0;x<S;x++){auto* d=&sheet[(size_t(y)*S*4+v*S+x)*4];const uint8_t* s=&px[(size_t(y)*S+x)*4];if(s[3]){memcpy(d,s,4);}else{d[0]=d[1]=d[2]=40;d[3]=255;}}}
 Com<IWICImagingFactory> wic;check(CoCreateInstance(CLSID_WICImagingFactory,nullptr,CLSCTX_INPROC_SERVER,IID_PPV_ARGS(&wic)),"wic");Com<IWICStream> stream;wic->CreateStream(&stream);check(stream->InitializeFromFilename(out.wstring().c_str(),GENERIC_WRITE),"stream");Com<IWICBitmapEncoder> encoder;wic->CreateEncoder(GUID_ContainerFormatPng,nullptr,&encoder);encoder->Initialize(stream.Get(),WICBitmapEncoderNoCache);Com<IWICBitmapFrameEncode> frame;Com<IPropertyBag2> props;encoder->CreateNewFrame(&frame,&props);frame->Initialize(props.Get());frame->SetSize(S*4,S);WICPixelFormatGUID format=GUID_WICPixelFormat32bppBGRA;frame->SetPixelFormat(&format);frame->WritePixels(S,S*4*4,UINT(sheet.size()),sheet.data());frame->Commit();encoder->Commit();return 0;
 }catch(const std::exception& e){atomicWrite(out.wstring()+L".error.txt",e.what());return 1;}}
}
