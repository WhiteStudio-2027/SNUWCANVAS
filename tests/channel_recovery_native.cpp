#include "model.hpp"
#include <iostream>
using namespace snuw;
void require(bool ok,const char* message){if(!ok)throw std::runtime_error(message);}
template<class F> void rejects(F action,const char* message){bool rejected=false;try{action();}catch(const std::exception&){rejected=true;}require(rejected,message);}
int wmain(int argc,wchar_t** argv){try{
 require(argc==2,"Fixture directory missing");fs::path root=argv[1];Store store(root);store.load();store.workspaceScope=std::string(64,'a');
 auto first=store.active;store.current()["name"]="아리스";store.current()["pinned"]=true;
 auto folder=addProjectFolder(store.doc,"게임");store.current()["folder_id"]=folder;
 store.state["drafts"]["prompt"]="아리스, 원본 프롬프트";store.state["negative"]="원본 제외";
 store.state["project"]["references"]=json::array({{{"path","reference.png"},{"role","character"}}});
 store.settings["steps"]="20";store.settings["api_key"]="never-archive";store.settings["content_mode"]="hardcore";
 store.save();store.current()["storyboard"]=initialStoryboard(store.state);store.save();auto original=store.current();
 atomicWrite(root/"generated"/first/"keep.png","image bytes");store.create("다른 채널");auto second=store.active;store.switchTo(first);
 store.state["drafts"]["prompt"]="삭제 직전 수정";store.trashCurrentChannel();
 require(store.active==second&&channelInTrash(store.doc,first),"Deletion did not archive channel");
 require(store.doc["channel_trash"].dump().find("never-archive")==std::string::npos,"Credentials archived");
 require(readFile(root/"generated"/first/"keep.png")=="image bytes","Image changed on delete");
 Store loaded(root);loaded.workspaceScope=store.workspaceScope;loaded.load();auto token=str(loaded.doc["channel_trash"][0],"token");
 auto restored=loaded.restoreDeletedChannel(token);require(restored==first&&loaded.active==second,"Restore changed ID or active input context");
 loaded.switchTo(first);require(str(loaded.state["drafts"],"prompt")=="삭제 직전 수정","Latest draft lost");
 require(loaded.current()["storyboard"]["active_panel"]==original["storyboard"]["active_panel"],"Storyboard IDs changed");
 require(loaded.state["project"]["references"]==original["state"]["project"]["references"],"References lost");
 require(flag(loaded.current(),"pinned")&&str(loaded.current(),"folder_id")==folder,"Folder or pin lost");
 require(str(loaded.settings,"content_mode")=="hardcore"&&str(loaded.settings,"api_key")=="never-archive","Current account settings replaced");
 require(loaded.doc["channel_trash"].empty(),"Restored entry remained in trash");
 rejects([&]{loaded.restoreDeletedChannel(token);},"Duplicate restore accepted");loaded.save();
 Store restarted(root);restarted.workspaceScope=store.workspaceScope;restarted.load();require(restarted.active==first&&restarted.doc["channels"].size()==2,"Restoration not durable");
 // Missing folder falls back to the root; conflicting IDs and foreign accounts never overwrite data.
 restarted.trashCurrentChannel();auto entry=restarted.doc["channel_trash"][0];token=str(entry,"token");
 restarted.doc["channels"].push_back(entry["channel"]);auto before=restarted.doc["channels"];
 rejects([&]{restarted.restoreDeletedChannel(token);},"ID collision accepted");require(restarted.doc["channels"]==before,"Collision overwrote channel");restarted.doc["channels"].erase(restarted.doc["channels"].end()-1);
 restarted.doc["channel_trash"][0]["scope"]=std::string(64,'b');rejects([&]{restarted.restoreDeletedChannel(token);},"Foreign trash accepted");
 restarted.doc["channel_trash"][0]["scope"]=store.workspaceScope;
 restarted.doc["channel_trash"][0]["channel"]["state"]["negative"]=17;rejects([&]{restarted.restoreDeletedChannel(token);},"Corrupt snapshot accepted");
 restarted.doc["channel_trash"][0]=entry;removeProjectFolder(restarted.doc,folder);restarted.restoreDeletedChannel(token);
 require(projectFolder(restarted.doc,restarted.doc["channels"][0]).empty(),"Missing folder not handled");
 // A failed atomic write must leave the channel list and trash intact.
 restarted.switchTo(first);restarted.save();before=restarted.doc;auto file=root/"config/channels.json";
 require(SetFileAttributesW(file.c_str(),FILE_ATTRIBUTE_READONLY),"Cannot prepare read-only fixture");
 rejects([&]{restarted.trashCurrentChannel();},"Read-only save accepted");SetFileAttributesW(file.c_str(),FILE_ATTRIBUTE_NORMAL);
 require(restarted.doc==before,"Failed delete mutated channel list");
 // The only remaining open channel still produces a valid replacement on deletion.
 Store single(root/"single");single.load();auto only=single.active;single.trashCurrentChannel();require(single.active!=only&&single.doc["channels"].size()==1,"Last-channel delete invalid");
 // A read-only secondary session must not report failure after committing the canonical channel list.
 Store secondary(root/"secondary");secondary.load();secondary.save();auto secondaryId=secondary.active;auto session=secondary.root/"config/canvas_session.json";
 require(SetFileAttributesW(session.c_str(),FILE_ATTRIBUTE_READONLY),"Cannot prepare secondary read-only fixture");
 secondary.trashCurrentChannel();secondary.restoreDeletedChannel(str(secondary.doc["channel_trash"][0],"token"));
 SetFileAttributesW(session.c_str(),FILE_ATTRIBUTE_NORMAL);Store secondaryRestart(secondary.root);secondaryRestart.load();
 require(secondaryRestart.doc["channels"].size()==2&&!channelInTrash(secondaryRestart.doc,secondaryId),"Canonical recovery was not durable with blocked session");
 // Metadata recovery restores generation inputs only, with account isolation and the original channel ID.
 auto metadata=json{{"settings",{{"channel_id",std::string(32,'c')},{"channel_name","과거 채널"},{"_local_account_scope",store.workspaceScope},{"api_key","foreign-secret"},{"content_mode","standard"},{"output","other-account"},{"steps","8"}}},{"drafts",{{"prompt","이미지 기록"}}},{"negative","제외"},{"project",{{"references",json::array()}}}};
 auto key=restarted.restoreChannelFromMetadata(metadata);restarted.switchTo(key);
 require(key==std::string(32,'c')&&str(restarted.state["drafts"],"prompt")=="이미지 기록","Metadata recovery lost inputs");
 require(str(restarted.settings,"output")==utf8((root/"generated"/key).wstring()),"Unsafe output restored");
 require(str(restarted.settings,"api_key")=="never-archive"&&str(restarted.settings,"content_mode")=="hardcore","Metadata replaced credentials or channel mode");
 rejects([&]{restarted.restoreChannelFromMetadata(metadata);},"Metadata collision accepted");metadata["settings"]["_local_account_scope"]=std::string(64,'b');rejects([&]{restarted.restoreChannelFromMetadata(metadata);},"Foreign metadata accepted");
 require(readFile(root/"generated"/first/"keep.png")=="image bytes","Recovery touched images");
 std::cout<<"channel recovery: all checks passed\n";return 0;
 }catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}
