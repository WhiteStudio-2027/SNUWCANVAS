#pragma once
#include "model.hpp"
#include "output_layout.hpp"
#include <bcrypt.h>
#include "identity.hpp"
#include "account_session.hpp"
namespace snuw {
#ifdef SNUW_CUSTOM_SERVER
inline constexpr bool customServerEdition=true;
#else
inline constexpr bool customServerEdition=false;
#endif

struct Internet {HINTERNET h=nullptr;Internet()=default;explicit Internet(HINTERNET p):h(p){}~Internet(){if(h)WinHttpCloseHandle(h);}Internet(const Internet&)=delete;operator HINTERNET()const{return h;}};
struct Url {std::wstring host,path;INTERNET_PORT port;bool secure;explicit Url(const std::string& value){auto s=wide(value);URL_COMPONENTS u{};u.dwStructSize=sizeof u;u.dwHostNameLength=u.dwUrlPathLength=u.dwExtraInfoLength=DWORD(-1);if(!WinHttpCrackUrl(s.c_str(),0,0,&u)||(u.nScheme!=INTERNET_SCHEME_HTTP&&u.nScheme!=INTERNET_SCHEME_HTTPS)||u.dwUserNameLength||u.dwPasswordLength)throw std::runtime_error("HTTP(S) 서버 주소를 확인하세요.");host.assign(u.lpszHostName,u.dwHostNameLength);path.assign(u.lpszUrlPath,u.dwUrlPathLength);if(u.dwExtraInfoLength)path.append(u.lpszExtraInfo,u.dwExtraInfoLength);if(path.empty())path=L"/";port=u.nPort;secure=u.nScheme==INTERNET_SCHEME_HTTPS;}};
inline std::string normalizeServerAddress(std::string value){
 auto first=value.find_first_not_of(" \t\r\n"),last=value.find_last_not_of(" \t\r\n");if(first==std::string::npos)throw std::runtime_error("서버 주소를 입력하세요.");value=value.substr(first,last-first+1);
 if(value.find_first_of(" \t\r\n")!=std::string::npos)throw std::runtime_error("서버 주소에 공백을 넣을 수 없습니다.");
 if(value.find("://")==std::string::npos){if(value.find(':')==std::string::npos||value.back()==']')value+=":8000";value="http://"+value;}
 if(value.find_first_of("@?#")!=std::string::npos)throw std::runtime_error("계정 정보나 쿼리 없이 서버 주소만 입력하세요.");
 Url parsed(value);if(parsed.host.empty()||parsed.port==0)throw std::runtime_error("서버 IP와 포트를 확인하세요.");if(!parsed.path.empty()&&parsed.path!=L"/")throw std::runtime_error("서버 IP와 포트만 입력하세요. 예: 192.168.0.107:8000");while(!value.empty()&&value.back()=='/')value.pop_back();return value;
}
inline constexpr const char* serverHtmlError="서버 대신 웹 페이지가 응답했습니다. 네트워크 차단 여부를 운영자에게 확인하세요.";
inline constexpr const char* serverJsonError="서버 응답을 확인할 수 없습니다. 잠시 후 다시 시도하거나 운영자에게 문의하세요.";
inline std::string publicErrorMessage(const json& envelope){auto message=str(envelope,"public_message");if(message.empty()||message.size()>1024)return "";auto reference=str(envelope,"request_id");if(reference.size()==16&&reference.find_first_not_of("0123456789abcdef")==std::string::npos)message+=" (오류 번호: "+reference+")";return message;}
inline std::string userError(const std::string& message){
 if(message.find("[COMFY_VALIDATION]")!=std::string::npos||message.find("ComfyUI rejected workflow")!=std::string::npos)return "생성 엔진이 모델 또는 워크플로우 설정을 거절했습니다. 서버 설치·복구 후 다시 시도하세요. 상세 원인은 서버 로그의 reason 항목을 확인하세요.";
 if(message.find("[COMFY_CONNECTION]")!=std::string::npos||message.find("ComfyUI connection failed")!=std::string::npos)return "이미지 생성 엔진에 연결하지 못했습니다. 서버 PC의 ComfyUI 실행 상태를 확인하세요.";
 if(message.find("[COMFY_RESPONSE]")!=std::string::npos)return "생성 엔진이 작업 ID를 반환하지 않았습니다. 서버의 ComfyUI 로그를 확인하세요.";
 if(message.find("Privacy consent registration required")!=std::string::npos)return "개인정보 안내 확인과 기기 등록이 필요합니다. 다시 로그인해 주세요.";
 if(message.find("Server access required")!=std::string::npos)return "메인 서버 접속 암호 확인이 필요합니다. 로그아웃 후 다시 로그인하세요.";
 if(message.find("Server access password invalid")!=std::string::npos)return "메인 서버 접속 암호를 확인하세요.";
 if(message.find("Server access password is not configured")!=std::string::npos)return "서버 관리자가 접속 암호를 먼저 설정해야 합니다.";

 if(message.find("Stop training before modifying")!=std::string::npos)return "학습을 중지한 뒤 모델 또는 프로필을 수정하세요.";
 if(message.find("Delete trained model before changing base")!=std::string::npos)return "학습 모델을 먼저 삭제한 뒤 기반 모델을 변경하세요.";
 if(message.find("Trained model deletion failed")!=std::string::npos)return "학습 모델 파일을 삭제하지 못했습니다. 서버 파일 권한을 확인한 뒤 다시 시도하세요.";
 if(message.find("Training is not enabled for this API key")!=std::string::npos)return "서버에서 이 계정의 학습 허용 설정이 필요합니다.";
 if(message.find("Stop training before deleting")!=std::string::npos)return "학습을 중지한 뒤 이미지를 삭제하세요.";
 if(message.find("Reference deletion incomplete")!=std::string::npos)return "일부 파일을 삭제하지 못했습니다. 다시 삭제해 주세요.";
 if(message.find("restricted to standard")!=std::string::npos)return "이 계정의 하드코어 권한을 확인하지 못했습니다. 다시 로그인하거나 관리자에게 문의하세요.";
 if(message.find("HTTP 401")!=std::string::npos)return "로그인이 만료되었습니다. 다시 로그인하세요.";
 if(message.find("HTTP 403")!=std::string::npos||message.find("안전 모드")!=std::string::npos)return "권한 또는 콘텐츠 검사로 요청이 제한되었습니다. 현재 모드와 입력 내용을 확인하세요.";
 if(message.find("HTTP 429")!=std::string::npos)return "서버 요청이 많습니다. 잠시 후 다시 시도하세요.";
 if(message.find("HTTP 5")!=std::string::npos)return "서버에서 요청을 처리하지 못했습니다. 잠시 후 다시 시도하세요.";
 if(message.find("Generation quota exceeded")!=std::string::npos)return "이미지 생성 한도를 모두 사용했습니다. 관리자에게 한도 변경을 요청하세요.";
 if(message.rfind("[json.exception",0)==0||message.rfind("{",0)==0)return serverJsonError;
 if(message=="stoi"||message=="stod"||message=="stoll")return "숫자 설정값을 확인하세요.";
 if(message.rfind("filesystem error:",0)==0)return "파일 작업을 완료하지 못했습니다. 저장 공간과 폴더 권한을 확인하세요.";
 if(message.size()>400)return "요청 처리 중 오류가 발생했습니다. 설정을 확인한 뒤 다시 시도하세요.";
 return message;
}
struct Response {DWORD code=0;std::string data;std::string retry;std::string media;json object()const{auto type=media;std::transform(type.begin(),type.end(),type.begin(),[](unsigned char c){return char(std::tolower(c));});if(type.find("text/html")!=std::string::npos)throw std::runtime_error(serverHtmlError);if(data.empty())return json::object();auto value=json::parse(data,nullptr,false);if(value.is_discarded())throw std::runtime_error(serverJsonError);return value;} };
inline std::string localAccountScope(const std::string& server,const std::string& account){if(account.empty()||account.size()>200)throw std::runtime_error("로그인 계정 식별자를 확인할 수 없습니다.");Url url(server);auto host=url.host;std::transform(host.begin(),host.end(),host.begin(),::towlower);return sha256(std::string(url.secure?"https://":"http://")+utf8(host)+":"+std::to_string(url.port)+"\n"+account);}
inline bool localOutputAllowed(const json& cfg,const fs::path& file){if(str(cfg,"_local_account_scope").empty())return true;try{auto root=fs::weakly_canonical(fs::path(wide(str(cfg,"_local_workspace_root"))));auto path=fs::weakly_canonical(file);auto relative=path.lexically_relative(root.parent_path());return relative.empty()||relative.is_absolute()||*relative.begin()==L".."||*relative.begin()==root.filename();}catch(...){return false;}}
inline fs::path localImageMarker(const json& cfg,const fs::path& file){return fs::path(wide(str(cfg,"_local_workspace_root")))/"config/owned-images"/(sha256(utf8(fs::absolute(file).lexically_normal().wstring())).substr(0,32)+".json");}
inline void registerLocalImage(const json& cfg,const fs::path& file){if(str(cfg,"_local_account_scope").empty())return;atomicWrite(localImageMarker(cfg,file),json{{"scope",str(cfg,"_local_account_scope")},{"content_mode",str(cfg,"content_mode","standard")},{"path",utf8(fs::absolute(file).lexically_normal().wstring())},{"page_id",str(cfg,"page_id")},{"panel_id",str(cfg,"panel_id")}}.dump());}
inline std::string localImagePanel(const json& cfg,const fs::path& file){try{auto marker=readJson(localImageMarker(cfg,file));auto panel=str(marker,"panel_id");if(boardId(panel))return panel;}catch(...){}try{auto metadata=readJson(imageMetadataPath(file));auto panel=str(metadata.value("settings",json::object()),"panel_id");if(boardId(panel))return panel;}catch(...){}return "";}
inline bool imageIsHardcore(const json& cfg,const fs::path& file){try{if(structuredHardcoreImage(file))return true;}catch(...){return true;}try{if(str(readJson(localImageMarker(cfg,file)),"content_mode")=="hardcore")return true;}catch(...){}try{return str(readJson(imageMetadataPath(file)).value("settings",json::object()),"content_mode")=="hardcore";}catch(...){return false;}}
inline bool localImageVisible(const json& cfg,const fs::path& file){if(str(cfg,"_local_account_scope").empty())return true;if(!localOutputAllowed(cfg,file))return false;try{auto root=fs::weakly_canonical(fs::path(wide(str(cfg,"_local_workspace_root"))))/"generated";auto path=fs::weakly_canonical(file);auto relative=path.lexically_relative(root);if(!relative.empty()&&!relative.is_absolute()&&*relative.begin()!=L"..")return true;auto marker=readJson(localImageMarker(cfg,file));return str(marker,"scope")==str(cfg,"_local_account_scope")&&str(marker,"path")==utf8(fs::absolute(file).lexically_normal().wstring());}catch(...){return false;}}
inline std::string joinUrl(const std::string& base,const std::string& path){if(path.rfind("http://",0)==0||path.rfind("https://",0)==0)return path;auto s=base;while(!s.empty()&&s.back()=='/')s.pop_back();return s+(path.empty()||path[0]=='/'?"":"/")+path;}
inline bool sameOrigin(const std::string& a,const std::string& b){Url x(a),y(b);return _wcsicmp(x.host.c_str(),y.host.c_str())==0&&x.port==y.port&&x.secure==y.secure;}

inline constexpr const char* MAIN_SERVER_URL="http://1.240.182.65:8000";
inline constexpr const char* LOCAL_SERVER_URL="http://localhost:8000";
inline std::mutex serverAccessMutex;inline std::string serverAccessOrigin,serverAccessToken;inline ULONGLONG serverAccessExpires=0;
inline bool mainServer(const std::string& base){try{return Url(base).host==L"1.240.182.65";}catch(...){return false;}}
inline std::string serverAccessFor(const std::string& url){std::lock_guard lock(serverAccessMutex);return !serverAccessOrigin.empty()&&GetTickCount64()<serverAccessExpires&&sameOrigin(serverAccessOrigin,url)?serverAccessToken:"";}
inline thread_local const char* networkMode="standard";
inline thread_local const std::atomic_bool* networkStop=nullptr;
inline thread_local auto networkDeadline=std::chrono::steady_clock::time_point::max();
struct NetworkScope {
 const std::atomic_bool* oldStop;const std::atomic_bool* oldLegalStop;std::chrono::steady_clock::time_point oldDeadline;const char* oldMode;
 NetworkScope(const std::atomic_bool* flag,std::chrono::steady_clock::time_point deadline,const std::string& mode="standard"):oldStop(networkStop),oldLegalStop(legalCancellationStop),oldDeadline(networkDeadline),oldMode(networkMode){networkStop=flag;legalCancellationStop=flag;networkDeadline=deadline;networkMode=mode=="hardcore"?"hardcore":"standard";}
 ~NetworkScope(){networkStop=oldStop;legalCancellationStop=oldLegalStop;networkDeadline=oldDeadline;networkMode=oldMode;}
};
inline bool accountControlRequest(const Url& url){
 auto path=utf8(url.path);auto query=path.find('?');if(query!=std::string::npos)path.resize(query);
 return path.find("/api/auth/")!=std::string::npos||path.ends_with("/api/version")||path.ends_with("/api/legal")||path.ends_with("/api/devices/register");
}
struct AsyncTransfer {
 HINTERNET handle=nullptr;std::mutex mutex;std::condition_variable cv;bool ready=false,closed=false,armed=false;DWORD error=0,bytes=0;char buffer[65536];
 explicit AsyncTransfer(HINTERNET h):handle(h){if(!h)throw std::runtime_error("서버 요청 준비 실패");}
 static void CALLBACK callback(HINTERNET,DWORD_PTR context,DWORD status,LPVOID data,DWORD length){
  if(!context)return;auto* self=reinterpret_cast<AsyncTransfer*>(context);std::lock_guard lock(self->mutex);
  if(status==WINHTTP_CALLBACK_STATUS_HANDLE_CLOSING)self->closed=true;
  else if(status==WINHTTP_CALLBACK_STATUS_REQUEST_ERROR){self->error=((WINHTTP_ASYNC_RESULT*)data)->dwError;self->ready=true;}
  else if(status==WINHTTP_CALLBACK_STATUS_SENDREQUEST_COMPLETE||status==WINHTTP_CALLBACK_STATUS_HEADERS_AVAILABLE||status==WINHTTP_CALLBACK_STATUS_READ_COMPLETE||status==WINHTTP_CALLBACK_STATUS_DATA_AVAILABLE){self->bytes=status==WINHTTP_CALLBACK_STATUS_DATA_AVAILABLE&&data&&length>=sizeof(DWORD)?*static_cast<DWORD*>(data):status==WINHTTP_CALLBACK_STATUS_READ_COMPLETE?length:0;self->ready=true;}
  self->cv.notify_all();
 }
 void start(){DWORD_PTR context=(DWORD_PTR)this;check(WinHttpSetOption(handle,WINHTTP_OPTION_CONTEXT_VALUE,&context,sizeof context)?S_OK:E_FAIL,"통신 컨텍스트 초기화 실패");if(WinHttpSetStatusCallback(handle,callback,WINHTTP_CALLBACK_FLAG_ALL_COMPLETIONS|WINHTTP_CALLBACK_FLAG_HANDLES,0)==WINHTTP_INVALID_STATUS_CALLBACK)throw std::runtime_error("비동기 통신 초기화 실패");armed=true;}
 template<class F> DWORD operation(F invoke,const std::atomic_bool* stop,std::chrono::steady_clock::time_point deadline){
  if(stop&&*stop)throw std::runtime_error("취소됨");if(std::chrono::steady_clock::now()>=deadline)throw std::runtime_error("작업 제한 시간 초과");
  {std::lock_guard lock(mutex);ready=false;error=bytes=0;}
  if(!invoke()&&GetLastError()!=ERROR_IO_PENDING)throw std::runtime_error("서버 통신 실패 ("+std::to_string(GetLastError())+")");
  std::unique_lock lock(mutex);for(;;){if(stop&&*stop)throw std::runtime_error("취소됨");if(std::chrono::steady_clock::now()>=deadline)throw std::runtime_error("작업 제한 시간 초과");if(ready)break;cv.wait_for(lock,std::chrono::milliseconds(25));}
  if(error)throw std::runtime_error("서버 통신 실패 ("+std::to_string(error)+")");return bytes;
 }
 ~AsyncTransfer(){if(handle){WinHttpCloseHandle(handle);if(armed){std::unique_lock lock(mutex);cv.wait(lock,[&]{return closed;});}}}
 operator HINTERNET()const{return handle;}
};
struct HttpResponseError:std::runtime_error {DWORD status;bool consentChanged;HttpResponseError(DWORD code,bool changed,const std::string& message):std::runtime_error(message),status(code),consentChanged(changed){}};
inline thread_local bool deviceRegistrationActive=false,consentRetryActive=false;
inline auto& deviceRegistrationReady(){static std::map<std::string,std::chrono::steady_clock::time_point> ready;return ready;}
inline Response request(const std::string& method,const std::string& url,const std::string& key="",const std::string& body="",const std::string& content="application/json",const std::atomic_bool* stop=nullptr,size_t limit=256*1024*1024,int timeoutMs=240000,std::function<void(const std::string&)> onChunk={},const std::string& uploadToken=""){
 std::string bearer;if(key==accountCredential){if(!accountSession)throw std::runtime_error("먼저 로그인하세요.");bearer=accountSession->authorization(url,sameOrigin,[](const std::string& server,const std::string& token){auto result=request("POST",joinUrl(server,"/api/auth/refresh"),"",json{{"refresh_token",token}}.dump(),"application/json",nullptr,65536,15000);if(result.code!=200)throw std::runtime_error("로그인 갱신 대기 중입니다. 잠시 후 다시 시도하세요.");return result.object();},networkAccountOwner?*networkAccountOwner:std::string());}
 beforeDeviceRequest(url,key);
 if(!stop)stop=networkStop;auto deadline=std::min(networkDeadline,std::chrono::steady_clock::now()+std::chrono::milliseconds(timeoutMs));
 Url u(url);if(std::string(networkMode)!="standard"&&std::string(networkMode)!="hardcore")throw std::runtime_error("콘텐츠 모드 오류");if(key.find_first_of("\r\n")!=std::string::npos)throw std::runtime_error("비밀키에 줄바꿈이 있습니다.");
 Internet session(WinHttpOpen(L"SNUWCANVAS/Native",WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY,WINHTTP_NO_PROXY_NAME,WINHTTP_NO_PROXY_BYPASS,WINHTTP_FLAG_ASYNC));if(!session.h)throw std::runtime_error("네트워크 초기화 실패");WinHttpSetTimeouts(session,10000,10000,30000,std::max(30000,timeoutMs));
 Internet connection(WinHttpConnect(session,u.host.c_str(),u.port,0));AsyncTransfer req(WinHttpOpenRequest(connection,wide(method).c_str(),u.path.c_str(),nullptr,WINHTTP_NO_REFERER,WINHTTP_DEFAULT_ACCEPT_TYPES,u.secure?WINHTTP_FLAG_SECURE:0));req.start();DWORD redirect=WINHTTP_OPTION_REDIRECT_POLICY_NEVER;WinHttpSetOption(req,WINHTTP_OPTION_REDIRECT_POLICY,&redirect,sizeof redirect);
 auto requestMode=accountControlRequest(u)?"standard":networkMode;
 std::wstring headers=L"X-Client-Version: "+wide(CLIENT_VERSION)+L"\r\n";if(deviceIdentity)headers+=L"X-Client-Id: "+wide(deviceIdentity->uuid)+L"\r\n";headers+=L"Content-Type: "+wide(content)+L"\r\nX-Content-Mode: "+wide(requestMode)+L"\r\n";if(!bearer.empty())headers+=L"Authorization: Bearer "+wide(bearer)+L"\r\n";else if(!key.empty())headers+=L"X-API-Key: "+wide(key)+L"\r\n";
 if(!uploadToken.empty()){if(uploadToken.size()!=32||uploadToken.find_first_not_of("0123456789abcdef")!=std::string::npos)throw std::runtime_error("모델 전송 토큰 오류");headers+=L"X-Model-Upload-Token: "+wide(uploadToken)+L"\r\n";}
 auto entryToken=serverAccessFor(url);if(!entryToken.empty()){headers+=L"X-Server-Access: "+wide(entryToken)+L"\r\n";DWORD redirectPolicy=WINHTTP_OPTION_REDIRECT_POLICY_NEVER;WinHttpSetOption(req,WINHTTP_OPTION_REDIRECT_POLICY,&redirectPolicy,sizeof redirectPolicy);}
 req.operation([&]{return WinHttpSendRequest(req,headers.c_str(),DWORD(-1),body.empty()?WINHTTP_NO_REQUEST_DATA:(void*)body.data(),DWORD(body.size()),DWORD(body.size()),(DWORD_PTR)&req);},stop,deadline);
 req.operation([&]{return WinHttpReceiveResponse(req,nullptr);},stop,deadline);
 Response out;DWORD n=sizeof out.code;WinHttpQueryHeaders(req,WINHTTP_QUERY_STATUS_CODE|WINHTTP_QUERY_FLAG_NUMBER,WINHTTP_HEADER_NAME_BY_INDEX,&out.code,&n,WINHTTP_NO_HEADER_INDEX);
 wchar_t media[256];n=sizeof media;if(WinHttpQueryHeaders(req,WINHTTP_QUERY_CONTENT_TYPE,nullptr,media,&n,nullptr))out.media=utf8(media);
 wchar_t retry[32];n=sizeof retry;if(WinHttpQueryHeaders(req,WINHTTP_QUERY_RETRY_AFTER,nullptr,retry,&n,nullptr))out.retry=utf8(retry);
 size_t receivedBytes=0;for(;;){DWORD readSize=sizeof req.buffer;if(onChunk&&out.code<300){auto available=req.operation([&]{return WinHttpQueryDataAvailable(req,nullptr);},stop,deadline);if(!available)break;readSize=std::min<DWORD>(available,sizeof req.buffer);}auto got=req.operation([&]{return WinHttpReadData(req,req.buffer,readSize,nullptr);},stop,deadline);if(!got)break;if(got>limit-receivedBytes)throw std::runtime_error("서버 응답 크기 제한 초과");receivedBytes+=got;if(onChunk&&out.code<300)onChunk(std::string(req.buffer,got));else out.data.append(req.buffer,got);}
 if(out.code>=300){std::string reason;try{auto j=out.object();reason=str(j,"error",str(j,"detail"));}catch(...){}if(out.code==403&&reason=="Server access required"){std::lock_guard lock(serverAccessMutex);serverAccessToken.clear();serverAccessExpires=0;}if(out.code==428&&reason=="Privacy consent registration required"&&!key.empty()&&!deviceRegistrationActive&&!consentRetryActive){{std::lock_guard lock(deviceRegistrationMutex);deviceRegistrationReady().clear();}struct RetryReset{~RetryReset(){consentRetryActive=false;}}reset;consentRetryActive=true;beforeDeviceRequest(url,key);return request(method,url,key,body,content,stop,limit,timeoutMs,onChunk,uploadToken);}if(out.code==429)return out;std::string publicReason;try{auto envelope=out.object();publicReason=publicErrorMessage(envelope);}catch(...){}throw HttpResponseError(out.code,out.code==409&&reason=="Consent changed; review current document",publicReason.empty()?"HTTP "+std::to_string(out.code)+(reason.empty()?"":" · "+reason):publicReason);}return out;
}


#include "server_access_client.hpp"
inline int accountSessionTest(const fs::path& folder,const std::string& base){try{deviceIdentity=std::make_shared<DeviceIdentity>(folder);deviceIdentity->accept(base,"session-test",sha256("Session test consent"),false);accountSession=std::make_shared<AccountSession>(folder);accountSession->accept(base,json{{"access_token",std::string(32,'a')},{"refresh_token",std::string(60,'r')},{"expires_in",1},{"account_id","test-account"}});accountSession=std::make_shared<AccountSession>(folder);std::exception_ptr error;std::mutex errors;auto call=[&]{try{NetworkScope generation(nullptr,std::chrono::steady_clock::now()+std::chrono::seconds(20),"hardcore");auto reply=request("GET",joinUrl(base,"/protected"),accountCredential).object();if(std::string(networkMode)!="hardcore")throw std::runtime_error("Generation mode was changed by token refresh");if(!reply.value("ok",false))throw std::runtime_error("Bearer request failed");}catch(...){std::lock_guard lock(errors);error=std::current_exception();}};std::thread one(call),two(call);one.join();two.join();if(error)std::rethrow_exception(error);bool blocked=false;try{request("GET","http://127.0.0.1:1/protected",accountCredential);}catch(...){blocked=true;}if(!blocked)throw std::runtime_error("Cross-origin session accepted");auto encrypted=readFile(folder/"config/account_session.bin");if(encrypted.find(std::string(32,'b'))!=std::string::npos||encrypted.find(std::string(60,'s'))!=std::string::npos)throw std::runtime_error("Plaintext token persisted");auto loggedOut=request("POST",joinUrl(base,accountLogoutPath(true)),accountCredential,"{}","application/json").object();if(!loggedOut.value("logged_out",false))throw std::runtime_error("Logout-all response failed");accountSession->clear();AccountSession cleared(folder);if(cleared.available())throw std::runtime_error("Logout did not clear session");atomicWrite(folder/"account-session-result.json",json{{"ok",true},{"gui_opened",false},{"cross_origin_blocked",blocked},{"logout_all",true}}.dump(2));return 0;}catch(const std::exception& e){atomicWrite(folder/"account-session-result.json",json{{"ok",false},{"error",e.what()},{"gui_opened",false}}.dump(2));return 1;}}
inline void beforeDeviceRequest(const std::string& url,const std::string& key){
 auto& active=deviceRegistrationActive;auto& ready=deviceRegistrationReady();
 if(active||!deviceIdentity||key.empty())return;Url parts(url);auto path=utf8(parts.path);
 for(auto publicRoute:{"/api/version","/api/legal","/api/devices/register","/api/auth/signup","/api/auth/login","/api/auth/refresh","/api/access/challenge","/api/access/unlock"})if(path.ends_with(publicRoute))return;
 bool api=false;size_t prefix=std::string::npos;for(auto route:{"/api/","/jobs","/generate","/prompt","/sessions","/images","/learning","/auth/info","/capabilities"}){auto pos=path.find(route);if(pos!=std::string::npos&&(prefix==std::string::npos||pos<prefix)){api=true;prefix=pos;}}if(!api)return;
 auto scheme=parts.secure?"https://":"http://";auto base=std::string(scheme)+(utf8(parts.host).find(':')!=std::string::npos?"["+utf8(parts.host)+"]":utf8(parts.host))+":"+std::to_string(parts.port)+path.substr(0,prefix);auto cache=base+"|"+(key==accountCredential&&accountSession?accountSession->registrationScope():sha256(key));
 std::lock_guard lock(deviceRegistrationMutex);if(ready.contains(cache)&&ready[cache]>std::chrono::steady_clock::now())return;
 struct Reset{bool& value;~Reset(){value=false;}}reset{active};active=true;
 auto version=request("GET",joinUrl(base,"/api/version"),key,"","application/json",nullptr,64*1024,15000).object();
 if(!version.contains("min_client_version"))throw std::runtime_error("서버 버전 응답 오류");
 for(int attempt=0;attempt<2;attempt++){
  auto policy=request("GET",joinUrl(base,"/api/legal"),key,"","application/json",nullptr,128*1024,15000).object();auto rev=str(policy,"version"),digest=str(policy,"digest"),text=str(policy,"text");if(rev.empty()||digest.size()!=64||text.empty())throw std::runtime_error("동의서 응답 오류");
  reviewConsent(base,rev,digest,text);bool hardware=deviceIdentity->hardware(base);
  json body={{"client_id",deviceIdentity->uuid},{"client_version",CLIENT_VERSION},{"consent_version",rev},{"consent_digest",digest},{"required_agreed",true},{"hardware_agreed",hardware}};if(hardware)body["hardware"]=deviceHardware();
  try{request("POST",joinUrl(base,"/api/devices/register"),key,body.dump(),"application/json",nullptr,64*1024,15000);}
  catch(const HttpResponseError& error){if(error.consentChanged){if(attempt==0)continue;throw std::runtime_error("이용동의 문서가 다시 변경되었습니다. 잠시 후 새 문서를 확인하세요.");}throw;}
  while(ready.size()>=64)ready.erase(ready.begin());ready[cache]=std::chrono::steady_clock::now()+std::chrono::seconds(60);return;
 }

}

inline int consentNetworkTest(const fs::path& folder,const std::string& base){try{
 deviceIdentity=std::make_shared<DeviceIdentity>(folder);deviceIdentity->accept(base,"consent-test",sha256("Consent transport fixture"),false);accountSession=std::make_shared<AccountSession>(folder);
 auto login=[&](char token,const std::string& account){accountSession->accept(base,json{{"access_token",std::string(40,token)},{"refresh_token",std::string(60,token)},{"expires_in",900},{"account_id",account}});};
 auto me=[&]{if(!request("GET",joinUrl(base,"/api/auth/me"),accountCredential).object().value("ok",false))throw std::runtime_error("Account device was not registered before auth/me");};
 login('a',"account-a");me();me();login('b',"account-b");me();
 if(!request("GET",joinUrl(base,"/api/retry"),accountCredential).object().value("ok",false))throw std::runtime_error("Consent recovery failed");
 bool bounded=false;try{request("GET",joinUrl(base,"/api/always428"),accountCredential);}catch(const std::exception& e){bounded=std::string(e.what()).find("Privacy consent registration required")!=std::string::npos;}
 if(!bounded)throw std::runtime_error("Consent retry did not stop");atomicWrite(folder/"consent-network-result.json",json{{"ok",true},{"bounded",bounded}}.dump());return 0;
 }catch(const std::exception& e){atomicWrite(folder/"consent-network-result.json",json{{"ok",false},{"error",e.what()}}.dump());return 1;}}
inline int foundationNetworkTest(const fs::path& folder,const std::string& base){try{deviceIdentity=std::make_shared<DeviceIdentity>(folder);auto policy=request("GET",joinUrl(base,"/api/legal"),"native-test-key").object();deviceIdentity->accept(base,str(policy,"version"),str(policy,"digest"),false);{NetworkScope generation(nullptr,std::chrono::steady_clock::now()+std::chrono::seconds(20),"hardcore");beforeDeviceRequest(joinUrl(base,"/jobs"),"native-test-key");}auto response=request("GET",joinUrl(base,"/protected"),"native-test-key").object();if(!response.value("ok",false))throw std::runtime_error("device registration failed");atomicWrite(folder/"foundation-network-result.json",json{{"ok",true},{"gui_opened",false},{"client_id",deviceIdentity->uuid},{"client_version",CLIENT_VERSION}}.dump(2));return 0;}catch(const std::exception& e){atomicWrite(folder/"foundation-network-result.json",json{{"ok",false},{"error",e.what()}}.dump(2));return 1;}}
inline std::string readReferenceBytes(const fs::path& file,size_t limit){std::ifstream input(fs::path(extendedWindowsPath(file)),std::ios::binary);if(!input)throw std::runtime_error("참조 이미지 파일을 읽을 수 없습니다.");std::string result;char chunk[65536];while(input){if(networkStop&&*networkStop)throw std::runtime_error("취소됨");if(std::chrono::steady_clock::now()>=networkDeadline)throw std::runtime_error("파일 읽기 제한 시간 초과");input.read(chunk,sizeof chunk);auto got=input.gcount();if(got>0){if(size_t(got)>limit-result.size())throw std::runtime_error("이미지 파일 크기를 확인하세요.");result.append(chunk,size_t(got));}}if(!input.eof()||result.empty())throw std::runtime_error("참조 이미지를 끝까지 읽을 수 없습니다.");return result;}
struct Multipart {std::string boundary="snuw"+id(),data;void field(const std::string& name,const std::string& value){data+="--"+boundary+"\r\nContent-Disposition: form-data; name=\""+name+"\"\r\n\r\n"+value+"\r\n";}void file(const std::string& name,const fs::path& p,size_t max=25*1024*1024,const std::string& expectedSha=""){std::error_code ec;auto size=fs::file_size(p,ec);if(ec||!size||size>max)throw std::runtime_error("이미지 파일 크기를 확인하세요.");auto bytes=readReferenceBytes(p,max);if(bytes.empty()||bytes.size()>max)throw std::runtime_error("이미지 파일 크기를 확인하세요.");if(!expectedSha.empty()&&sha256(bytes)!=expectedSha)throw std::runtime_error("선정한 후보 이미지가 변경되었습니다. 원본을 복원하거나 새 후보를 선택하세요.");auto filename=utf8(p.filename().wstring());for(auto& c:filename)if(c=='\r'||c=='\n'||c=='"')c='_';data+="--"+boundary+"\r\nContent-Disposition: form-data; name=\""+name+"\"; filename=\""+filename+"\"\r\nContent-Type: "+mime(p)+"\r\n\r\n"+bytes+"\r\n";}std::string type()const{return "multipart/form-data; boundary="+boundary;}std::string finish(){return data+"--"+boundary+"--\r\n";}};
inline std::string profileId(std::string value){if(value.empty()||value=="사용 안 함"||value=="서버 기본")return "";auto split=value.find(" | ");if(split!=std::string::npos)value=value.substr(0,split);if(value.size()!=32||value.find_first_not_of("0123456789abcdef")!=std::string::npos)throw std::runtime_error("목록에서 등록한 프로필을 선택하세요.");return value;}
inline json selectedProfiles(const json& cfg){json ids=json::array();if(flag(cfg,"consistency_enabled"))for(auto key:{"consistency_profile","style_profile"}){auto value=profileId(str(cfg,key));if(!value.empty())ids.push_back(value);}return ids;}
inline std::string referenceFileHash(const json& cfg,const json& ref){auto audition=str(ref,"audition_sha256"),source=str(ref,"source_sha256");if(!audition.empty()&&!source.empty()&&audition!=source)throw std::runtime_error("참조 이미지 지문이 서로 다릅니다.");auto expected=audition.empty()?source:audition;if(expected.empty())return "";if(expected.size()!=64||expected.find_first_not_of("0123456789abcdef")!=std::string::npos)throw std::runtime_error("참조 이미지 지문을 확인하세요.");auto provenance=ref.value("audition_source",json::object());auto mode=audition.empty()?str(ref,"source_mode"):str(provenance,"mode");if(mode!=str(cfg,"content_mode","standard")||!localImageVisible(cfg,wide(str(ref,"path")))||(str(cfg,"content_mode","standard")!="hardcore"&&imageIsHardcore(cfg,wide(str(ref,"path")))))throw std::runtime_error("참조 이미지를 추가한 계정과 모드를 확인하세요.");return expected;}
inline Multipart generationForm(const json& cfg,const json& state,const std::string& requestId){validate(cfg);Multipart m;m.field("content_mode",str(cfg,"content_mode","standard"));for(auto key:{"seed","width","height","ip_weight","ip_end","pose_strength","pose_end","count"})m.field(key,str(cfg,key));auto promptDrafts=wirePromptDrafts(state);for(auto& [key,label]:sections)m.field(key,str(promptDrafts,key));m.field("negative",str(state,"negative"));for(auto key:{"enhance","use_default_negative","quality_tags"})m.field(key,flag(cfg,key)?"true":"false");m.field("channel_id",str(cfg,"channel_id"));m.field("channel_name",str(cfg,"channel_name"));m.field("profile_ids",selectedProfiles(cfg).dump());if(state.contains("_entity_expectations"))m.field("entity_expectations",state["_entity_expectations"].dump());for(auto key:{"page_id","panel_id","panel_snapshot_hash"})if(!str(cfg,key).empty())m.field(key,str(cfg,key));m.field("learn_preferences",flag(cfg,"learn_preferences")?"true":"false");auto analysisModel=str(cfg,"learning_vision_model");m.field("analysis_model",flag(cfg,"learn_preferences")&&analysisModel!="사용 안 함"?analysisModel:"");m.field("request_id",requestId);m.field("advanced_settings",controls(cfg).dump());auto refs=state["project"].value("references",json::array());if(modelId(cfg)=="pixel_art"&&(!refs.empty()||!str(cfg,"initial_image").empty()||!selectedProfiles(cfg).empty()))throw std::runtime_error("픽셀아트는 참조 이미지·일관성·편집과 함께 사용할 수 없습니다. 참조를 제거하세요.");if(refs.size()>10)throw std::runtime_error("참조 이미지는 최대 10장입니다.");json options=json::array();int pose=0,other=0;for(auto& ref:refs){auto role=str(ref,"role");if(role=="pose")pose++;else other++;if(role!="pose"&&role!="character"&&role!="clothing"&&role!="style")throw std::runtime_error("참조 용도 오류");double weight=std::stod(str(ref,"weight")),end=std::stod(str(ref,"end"));if(!std::isfinite(weight)||weight<0||weight>2||!std::isfinite(end)||end<=0||end>1)throw std::runtime_error("참조 강도 범위 오류");m.file("references",wide(str(ref,"path")),25*1024*1024,referenceFileHash(cfg,ref));options.push_back({{"role",role},{"weight",weight},{"end",end}});}if(modelId(cfg)=="anima"&&(pose||other>4))throw std::runtime_error("Anima는 자세 참조 없이 최대 4장입니다.");if(modelId(cfg)!="anima"&&str(cfg,"workflow_profile").find("FLUX")==std::string::npos&&(pose>1||other>3))throw std::runtime_error("참조는 캐릭터·의상·화풍 3장, 자세 1장까지 가능합니다.");m.field("reference_options",options.dump());if(!str(cfg,"initial_image").empty())m.file("initial_image",wide(str(cfg,"initial_image")));return m;}
inline void libraryIndexAppend(const fs::path& workspaceRoot,const std::string& asset,const fs::path& file){if(workspaceRoot.empty()||asset.empty())return;static std::mutex lock;std::lock_guard guard(lock);try{fs::create_directories(workspaceRoot/L"config");std::ofstream out(workspaceRoot/L"config"/L"library_index.txt",std::ios::binary|std::ios::app);out<<asset<<char(9)<<utf8(file.wstring())<<char(10);}catch(...){}}
inline void saveImage(const fs::path& target,const std::string& bytes){Com<IWICImagingFactory> wic;check(CoCreateInstance(CLSID_WICImagingFactory,nullptr,CLSCTX_INPROC_SERVER,IID_PPV_ARGS(&wic)),"이미지 디코더 초기화 실패");Com<IWICStream> source;wic->CreateStream(&source);check(source->InitializeFromMemory((BYTE*)bytes.data(),DWORD(bytes.size())),"이미지 응답 오류");Com<IWICBitmapDecoder> decoder;check(wic->CreateDecoderFromStream(source.Get(),nullptr,WICDecodeMetadataCacheOnDemand,&decoder),"이미지가 아닌 서버 응답입니다.");Com<IWICBitmapFrameDecode> image;check(decoder->GetFrame(0,&image),"이미지 프레임 오류");UINT w=0,h=0;check(image->GetSize(&w,&h),"이미지 크기 오류");if(!w||!h||uint64_t(w)*h>100000000)throw std::runtime_error("이미지 크기를 확인하세요.");fs::create_directories(fs::path(extendedWindowsPath(target.parent_path())));auto tmp=target;tmp+=L"."+wide(id())+L".tmp";try{Com<IWICStream> stream;wic->CreateStream(&stream);check(stream->InitializeFromFilename(extendedWindowsPath(tmp).c_str(),GENERIC_WRITE),"이미지 저장 실패");Com<IWICBitmapEncoder> encoder;wic->CreateEncoder(GUID_ContainerFormatPng,nullptr,&encoder);check(encoder->Initialize(stream.Get(),WICBitmapEncoderNoCache),"PNG 인코더 오류");Com<IWICBitmapFrameEncode> frame;Com<IPropertyBag2> props;encoder->CreateNewFrame(&frame,&props);frame->Initialize(props.Get());frame->SetSize(w,h);WICPixelFormatGUID format=GUID_WICPixelFormat32bppBGRA;frame->SetPixelFormat(&format);check(frame->WriteSource(image.Get(),nullptr),"PNG 저장 오류");check(frame->Commit(),"이미지 저장 오류");check(encoder->Commit(),"이미지 저장 오류");frame.Reset();encoder.Reset();stream.Reset();if(!MoveFileExW(extendedWindowsPath(tmp).c_str(),extendedWindowsPath(target).c_str(),MOVEFILE_REPLACE_EXISTING|MOVEFILE_WRITE_THROUGH))throw std::runtime_error("이미지 파일 교체 오류");}catch(...){fs::remove(fs::path(extendedWindowsPath(tmp)));throw;}}
struct Event {std::string kind,project,text;json data;};
struct Task {std::string project,requestId;json cfg,state;bool editing=false;std::chrono::steady_clock::time_point queuedAt=std::chrono::steady_clock::now();};
inline void clientDiagnostic(const Task& task,const std::string& stage,json values=json::object())noexcept{try{
 if(!flag(task.cfg,"detailed_logs",true))return;
 auto root=fs::path(wide(str(task.cfg,"_local_workspace_root")));if(root.empty())root=fs::path(wide(str(task.cfg,"output")));
 if(root.empty())return;auto folder=root/L"config/diagnostics";fs::create_directories(folder);
 auto attrs=GetFileAttributesW(folder.c_str());if(attrs==INVALID_FILE_ATTRIBUTES||(attrs&FILE_ATTRIBUTE_REPARSE_POINT))return;SetFileAttributesW(folder.c_str(),attrs|FILE_ATTRIBUTE_HIDDEN);
 auto scope=str(task.cfg,"_local_account_scope");if(scope.size()!=64||scope.find_first_not_of("0123456789abcdef")!=std::string::npos)scope="local";
 auto file=folder/(L"client-"+wide(scope)+L".jsonl"),previous=folder/(L"client-"+wide(scope)+L".previous.jsonl");
 if(fs::is_symlink(file)||fs::is_symlink(previous))return;
 json row={{"schema",1},{"timestamp_unix_ms",std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::system_clock::now().time_since_epoch()).count()},{"request_id",task.requestId},{"channel_id",task.project},{"stage",stage},{"since_enqueue_seconds",std::chrono::duration<double>(std::chrono::steady_clock::now()-task.queuedAt).count()},{"values",values}};
 auto line=row.dump()+"\n";if(line.size()>65536)return;static std::mutex writeLock;std::lock_guard guard(writeLock);std::error_code ec;
 if(fs::exists(file)&&fs::file_size(file)>2*1024*1024){fs::remove(previous,ec);ec.clear();fs::rename(file,previous,ec);if(ec)return;}
 std::ofstream out(file,std::ios::binary|std::ios::app);out.write(line.data(),std::streamsize(line.size()));
 }catch(...){} }
class ClientRequestPulse {
 std::mutex mutex;std::condition_variable wake;std::atomic_bool halted=false;std::thread worker;
 std::string heartbeatUrl,apiKey;
public:
 ClientRequestPulse(const std::string& api,const std::string& key,const std::string& token,const std::string& mode){
  auto url=joinUrl(api,"/client-requests/"+token+"/heartbeat");
  heartbeatUrl=url;apiKey=key;
  try{auto reply=request("POST",url,key,"{}","application/json",nullptr,65536,5000);if(reply.code!=200||reply.object().value("client_liveness",0)!=1)throw std::runtime_error("Unsupported lease");}
  catch(const HttpResponseError& e){if(e.status==404||e.status==405)return;throw std::runtime_error("클라이언트 연결 감지를 확인할 수 없습니다. 서버 연결을 확인하세요.");}
  catch(...){throw std::runtime_error("클라이언트 연결 감지를 확인할 수 없습니다. 서버 연결을 확인하세요.");}
  worker=std::thread([this,url,key,mode]{
   std::unique_lock lock(mutex);
   while(!wake.wait_for(lock,std::chrono::seconds(10),[this]{return halted.load();})){
    lock.unlock();
    try{NetworkScope scope(&halted,std::chrono::steady_clock::now()+std::chrono::seconds(5),mode);request("POST",url,key,"{}","application/json",&halted,65536,5000);}catch(...){}
    lock.lock();
   }
  });
 }
 bool supported()const{return worker.joinable();}
 void bind(const std::string& job){if(!supported())return;auto reply=request("POST",heartbeatUrl+"?job_id="+job,apiKey,"{}","application/json",nullptr,65536,5000);if(reply.code!=200)throw std::runtime_error("서버 작업의 연결 감지를 설정하지 못했습니다.");}
 ~ClientRequestPulse(){halted=true;wake.notify_all();if(worker.joinable())worker.join();}
 ClientRequestPulse(const ClientRequestPulse&)=delete;
};
class Engine {
public:
 std::mutex mutex;std::condition_variable cv;std::deque<Task> tasks;std::deque<Event> events;std::atomic_bool stopping=false,cancel=false,busy=false,cancelling=false;std::string activeProject,activeRequest,jobId,jobApi,jobKey;std::thread worker,cancelWorker;
 Engine(){worker=std::thread([this]{CoInitializeEx(nullptr,COINIT_MULTITHREADED);loop();CoUninitialize();});}
 ~Engine(){stopping=true;cancel=true;cv.notify_all();if(worker.joinable())worker.join();if(cancelWorker.joinable())cancelWorker.join();}
 void event(Event e){std::lock_guard lock(mutex);events.push_back(std::move(e));}
 std::deque<Event> take(){std::lock_guard lock(mutex);std::deque<Event> out;out.swap(events);return out;}
 void enqueue(Task t){std::lock_guard lock(mutex);if(cancelling)throw std::runtime_error("서버 중지 확인 중입니다. 잠시 후 다시 시도하세요.");tasks.push_back(std::move(t));cv.notify_one();}
 bool locked(const std::string& p){std::lock_guard lock(mutex);if(busy&&p==activeProject)return true;for(auto& t:tasks)if(t.project==p)return true;return false;}
 void stop(){
  std::string api,key,token,jid,project;{std::lock_guard lock(mutex);tasks.clear();cancel=true;cv.notify_all();if(!busy||cancelling.exchange(true))return;api=jobApi;key=jobKey;token=activeRequest;jid=jobId;project=activeProject;}
  event({"cancelling",project,"로컬 작업 중지 · 서버 취소 전송 중",{}});
  if(cancelWorker.joinable())cancelWorker.join();cancelWorker=std::thread([this,api,key,token,jid,project]{bool confirmed=false;std::string reason;for(int attempt=0;attempt<3&&!confirmed;attempt++){try{try{if(request("POST",joinUrl(api,"/client-requests/"+token+"/cancel"),key,"{}","application/json",nullptr,1024*1024,5000).code==429)throw std::runtime_error("서버 취소 요청 제한 (HTTP 429)");}catch(const std::exception& e){if(std::string(e.what()).find("HTTP 404")==std::string::npos||jid.empty())throw;if(request("POST",joinUrl(api,"/jobs/"+jid+"/cancel"),key,"{}","application/json",nullptr,1024*1024,5000).code==429)throw std::runtime_error("서버 취소 요청 제한 (HTTP 429)");}confirmed=true;}catch(const std::exception& e){reason=e.what();if(attempt<2)std::this_thread::sleep_for(std::chrono::milliseconds(250));}}
   event({"cancelled",project,confirmed?"중지됨 · 서버 취소 확인":"로컬 작업은 중지했지만 서버 중지는 확인하지 못했습니다.",{{"confirmed",confirmed}}});cancelling=false;
  });
 }
 bool wait(int ms){for(int i=0;i<ms/50&&!stopping&&!cancel&&std::chrono::steady_clock::now()<networkDeadline;i++)std::this_thread::sleep_for(std::chrono::milliseconds(50));return !stopping&&!cancel;}
 fs::path download(const Task& t,const json& result,const std::string& prefix){auto transferStarted=std::chrono::steady_clock::now();clientDiagnostic(t,"download_started",{{"seed",result.value("seed",json())}});if(!t.editing&&t.state.contains("_entity_expectations")&&!flag(result,"entity_snapshot_verified"))throw std::runtime_error("서버가 컷의 항목 기준을 확인하지 않았습니다. 서버 버전을 확인하세요.");event({"transfer",t.project,"이미지 다운로드 중",{}});auto base=str(t.cfg,"api"),url=joinUrl(base,str(result,"image_url"));auto response=request("GET",url,sameOrigin(base,url)?str(t.cfg,"api_key"):"","","application/json",&cancel);auto outputRoot=fs::path(wide(str(t.cfg,"output")));atomicWrite(outputRoot/".snuw-output.json","{\"schema\":1}");auto path=outputDirectory(t.cfg)/(prefix+timestamp()+"_"+id().substr(0,8)+".png");if(!localOutputAllowed(t.cfg,path))throw std::runtime_error("다른 계정 작업 공간에는 저장할 수 없습니다.");saveImage(path,response.data);clientDiagnostic(t,"image_saved",{{"download_and_save_seconds",std::chrono::duration<double>(std::chrono::steady_clock::now()-transferStarted).count()},{"bytes",response.data.size()},{"server_request_id",str(result,"request_id")},{"seed",result.value("seed",json())}});registerLocalImage(t.cfg,path);if(!str(t.cfg,"_local_account_scope").empty())libraryIndexAppend(fs::path(wide(str(t.cfg,"_local_workspace_root"))),str(result,"asset_id"),path);if(flag(t.cfg,"save_metadata")){auto meta=imageMetadataPath(path);json data={{"settings",t.cfg},{"project",t.state["project"]},{"drafts",t.state["drafts"]},{"negative",t.state["negative"]},{"entity_expectations",t.state.value("_entity_expectations",json(nullptr))},{"result",result}};data["settings"].erase("api_key");data["settings"].erase("caption_api_key");atomicWrite(meta,data.dump(2));}auto eventData=result;eventData["content_mode"]=str(t.cfg,"content_mode","standard");if(!str(t.cfg,"_audition_run").empty())auditionEvent(t,"audition_image",{{"path",utf8(path.wstring())},{"sha256",sha256(readFile(path))}});repairEvent(t,"repair_image",{{"path",utf8(path.wstring())},{"asset_id",str(result,"asset_id")}});event({"image",t.project,utf8(path.wstring()),eventData});return path;}
 void repairEvent(const Task& task,const std::string& kind,json data){if(str(task.cfg,"_repair_run").empty())return;data["run"]=task.cfg["_repair_run"];data["attempt"]=task.cfg.value("_repair_attempt",0);data["scope"]=str(task.cfg,"_local_account_scope");event({kind,task.project,"",data});}
 void auditionEvent(const Task& task,const std::string& kind,json data){if(str(task.cfg,"_audition_run").empty())return;data["run"]=task.cfg["_audition_run"];data["index"]=task.cfg["_audition_index"];data["scope"]=str(task.cfg,"_local_account_scope");event({kind,task.project,"",data});}
 void run(Task t){if(cancel||stopping)return;json observed=flag(t.cfg,"_remove_background")?json{{"operation","background_removal"}}:controls(t.cfg);observed.erase("node_overrides");for(auto key:{"checkpoint","vae","lora","upscale_model","diffusion_model","text_encoder"})if(observed.contains(key)){auto value=str(observed,key);if(value.find(':')!=std::string::npos||value.starts_with("/")||value.starts_with("\\"))observed.erase(key);}clientDiagnostic(t,"started",{{"controls",observed},{"width",str(t.cfg,"width")},{"height",str(t.cfg,"height")},{"count",str(t.cfg,"count")},{"editing",t.editing}});int seconds=7200;try{seconds=std::clamp(std::stoi(str(t.cfg,"job_timeout_seconds","7200")),1,604800);}catch(...){}NetworkScope scope(&cancel,std::chrono::steady_clock::now()+std::chrono::seconds(seconds),str(t.cfg,"content_mode","standard"));auto base=str(t.cfg,"api"),key=str(t.cfg,"api_key");ClientRequestPulse pulse(base,key,t.requestId,str(t.cfg,"content_mode","standard"));if(!pulse.supported())clientDiagnostic(t,"client_liveness_unavailable",{{"requires_server_update",true}});std::string session=str(t.cfg,"editing_session"),pending=str(t.cfg,"editing_job");json initial;
  if(flag(t.cfg,"_remove_background")){Multipart form;form.file("image",wide(str(t.cfg,"background_source")),25*1024*1024);form.field("request_id",t.requestId);try{initial=request("POST",joinUrl(base,"/background-removal/jobs"),key,form.finish(),form.type(),nullptr).object();}catch(const HttpResponseError& e){if(e.status==404)throw std::runtime_error("서버에 배경 제거 기능이 없습니다. 서버를 먼저 업데이트하세요.");throw;}}
  else if(!str(t.cfg,"_audition_job").empty()){initial=request("GET",joinUrl(base,"/jobs/"+str(t.cfg,"_audition_job")),key,"","application/json",&cancel).object();}
  else if(t.editing){if(session.empty()){Multipart upload;upload.file("image",wide(str(t.cfg,"editing_image")),20*1024*1024);session=str(request("POST",joinUrl(base,"/sessions"),key,upload.finish(),upload.type(),&cancel).object(),"session_id");event({"settings",t.project,"",{{"editing_session",session}}});}if(!pending.empty())initial={{"id",pending}};else{json seed=nullptr;if(str(t.cfg,"seed")!="-1")seed=std::stoll(str(t.cfg,"seed"));initial=request("POST",joinUrl(base,"/sessions/"+session+"/edit?background=true"),key,json{{"text",str(t.cfg,"editing_instruction")},{"request_id",t.requestId},{"seed",seed},{"model",str(t.cfg,"editing_model")=="서버 기본"?"":str(t.cfg,"editing_model")},{"channel_id",str(t.cfg,"channel_id")},{"channel_name",str(t.cfg,"channel_name")},{"profile_ids",selectedProfiles(t.cfg)}}.dump(),"application/json",nullptr).object();}}
  else {if(t.state.contains("_entity_expectations")){auto checked=request("POST",joinUrl(base,"/learning/profiles/resolve"),key,json{{"sections",wirePromptDrafts(t.state)},{"profile_ids",selectedProfiles(t.cfg)},{"pipeline",modelId(t.cfg)},{"previous",t.state["_entity_expectations"]},{"verify",true}}.dump(),"application/json",&cancel,65536,10000);if(checked.code==429||!flag(checked.object(),"verified"))throw std::runtime_error("컷의 항목 기준을 갱신하거나 서버 버전을 확인하세요.");}auto form=generationForm(t.cfg,t.state,t.requestId);initial=request("POST",joinUrl(base,"/jobs"),key,form.finish(),form.type(),nullptr).object();}
  auto jid=str(initial,"id");clientDiagnostic(t,"accepted",{{"job_id",jid}});if(jid.empty())throw std::runtime_error("서버가 작업 ID를 반환하지 않았습니다.");auditionEvent(t,"audition_job",{{"job",jid}});repairEvent(t,"repair_job",{{"job",jid}});{std::lock_guard lock(mutex);jobId=jid;jobApi=base;jobKey=key;}pulse.bind(jid);if(t.editing)event({"settings",t.project,"",{{"editing_session",session},{"editing_job",jid},{"editing_request",t.requestId}}});
  size_t received=0;bool terminal=false;std::string pendingLine;
  auto consume=[&](const std::string& bytes){pendingLine+=bytes;if(pendingLine.size()>64*1024*1024)throw std::runtime_error("상태 응답 크기 제한 초과");size_t end;
   while((end=pendingLine.find('\n'))!=std::string::npos){auto line=pendingLine.substr(0,end);pendingLine.erase(0,end+1);if(line.empty()||line=="\r")continue;
    auto j=json::parse(line);auto status=str(j,"state");json measured={{"state",status}};auto progress=j.value("progress",json::object());if(progress.is_object())for(auto key:{"stage","value","total","percent"})if(progress.contains(key))measured[key]=progress[key];clientDiagnostic(t,"progress",measured);if(!str(t.cfg,"_audition_run").empty())j["_audition_run"]=t.cfg["_audition_run"];event({"progress",t.project,status,j});auto results=j.value("results",json::array());
    if(!t.editing){size_t first=j.contains("results_offset")?size_t(std::max<long long>(0,j.value("results_offset",0LL))):0;for(size_t i=0;i<results.size();++i){size_t absolute=first+i;if(absolute<received)continue;download(t,results[i],flag(t.cfg,"_remove_background")?"background_removed_":str(t.cfg,"version","v9")+"_");received=absolute+1;}}
    if(status=="completed"){if(t.editing&&!results.empty()){download(t,results.back(),"edit_");event({"history_ready",t.project,session,request("GET",joinUrl(base,"/sessions/"+session+"/history"),key).object()});event({"settings",t.project,"",{{"editing_job",""},{"editing_request",""}}});}terminal=true;}
    else if(status=="failed"||status=="cancelled"){if(t.editing)event({"settings",t.project,"",{{"editing_job",""},{"editing_request",""}}});throw std::runtime_error(status=="cancelled"?"서버에서 작업이 취소되었습니다.":(publicErrorMessage(j).empty()?userError(str(j,"error","서버에서 이미지 생성을 완료하지 못했습니다.")):publicErrorMessage(j)));}
    else if(status!="queued"&&status!="running")throw std::runtime_error("알 수 없는 서버 작업 상태: "+status);
   }
  };
  auto stream=request("GET",joinUrl(base,"/jobs/"+jid+"/events?incremental=1"),key,"","application/json",&cancel,size_t(1)<<40,seconds*1000,consume);
  if(stream.code==429)throw std::runtime_error("서버 요청 제한 · 잠시 후 다시 생성해 주세요.");
  if(!terminal)throw std::runtime_error("서버 상태 연결이 완료 전에 끊겼습니다. 진행 상태를 반복 조회하지 않습니다.");

 }
 void loop(){while(!stopping){Task task;{std::unique_lock lock(mutex);cv.wait(lock,[&]{return stopping||!tasks.empty();});if(stopping)return;task=std::move(tasks.front());tasks.pop_front();activeProject=task.project;activeRequest=task.requestId;jobApi=str(task.cfg,"api");jobKey=str(task.cfg,"api_key");jobId.clear();cancel=false;busy=true;}event({"started",task.project,"",{}});try{run(task);clientDiagnostic(task,cancel?"cancelled":"completed");auditionEvent(task,"audition_terminal",{{"success",!cancel},{"error",cancel?"중지됨":""}});repairEvent(task,"repair_terminal",{{"success",!cancel},{"error",cancel?"중지됨":""}});event({"done",task.project,cancel?"중지됨":"완료",{}});}catch(const std::exception& e){clientDiagnostic(task,cancel?"cancelled":"failed",{{"error_type","execution_error"}});auditionEvent(task,"audition_terminal",{{"success",false},{"error",userError(e.what())}});repairEvent(task,"repair_terminal",{{"success",false},{"error",userError(e.what())}});if(!cancel){event({"error",task.project,userError(e.what()),{}});std::lock_guard lock(mutex);tasks.clear();}}busy=false;}}
};
}
