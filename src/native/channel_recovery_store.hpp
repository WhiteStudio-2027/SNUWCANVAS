// Store members. The trash is committed in the same atomic file as the channel list.
void trashCurrentChannel(){
 {
  std::lock_guard lock(mutex);snapshot();auto next=doc;
  if(!next.contains("channel_trash"))next["channel_trash"]=json::array();
  if(!next["channel_trash"].is_array())throw std::runtime_error("채널 휴지통이 손상되어 삭제를 중단했습니다.");
  auto channel=checkedRecoveryChannel(current());size_t index=0;
  for(;index<next["channels"].size();index++)if(str(next["channels"][index],"id")==active)break;
  next["channel_trash"].push_back({{"token",id()},{"scope",workspaceScope},{"deleted_at",std::time(nullptr)},{"index",index},{"channel",channel}});
  next["channels"].erase(next["channels"].begin()+index);
  std::string selected;for(auto& c:next["channels"])if(!flag(c,"closed")){selected=str(c,"id");break;}
  if(selected.empty()){
   selected=id();auto fresh=newState(userDefaults());fresh["settings"]["output"]=utf8((root/"generated"/selected).wstring());
   next["channels"].push_back({{"id",selected},{"name","새 프로젝트"},{"pinned",false},{"state",fresh}});
  }
  next["active"]=selected;auto serialized=next.dump(2);atomicWrite(root/"config/channels.json",serialized);
  doc=std::move(next);lastDoc=serialized;active=selected;state=current()["state"];restore();
 }
 // channels.json is authoritative. A secondary session write must not turn a
 // committed deletion into an exception while the UI still shows the old channel.
}
std::string restoreDeletedChannel(const std::string& token){
 std::string key;
 {
  std::lock_guard lock(mutex);snapshot();auto next=doc;
  if(!next.contains("channel_trash")||!next["channel_trash"].is_array())throw std::runtime_error("삭제한 채널이 없습니다.");
  auto& trash=next["channel_trash"];auto found=std::find_if(trash.begin(),trash.end(),[&](auto& e){return e.is_object()&&str(e,"token")==token;});
  if(found==trash.end())throw std::runtime_error("복구할 채널을 찾을 수 없습니다.");
  if(str(*found,"scope")!=workspaceScope)throw std::runtime_error("다른 계정의 채널은 복구할 수 없습니다.");
  auto channel=checkedRecoveryChannel(found->at("channel"));key=str(channel,"id");
  for(auto& c:next["channels"])if(str(c,"id")==key)throw std::runtime_error("같은 채널이 이미 있습니다. 기존 채널은 변경하지 않았습니다.");
  channel["closed"]=false;channel["folder_id"]=projectFolder(next,channel);
  auto index=std::min(found->value("index",size_t(0)),next["channels"].size());
  next["channels"].insert(next["channels"].begin()+index,channel);trash.erase(found);
  for(auto& folder:next["folders"])if(str(folder,"id")==str(channel,"folder_id"))folder["collapsed"]=false;
  auto serialized=next.dump(2);atomicWrite(root/"config/channels.json",serialized);doc=std::move(next);lastDoc=serialized;
 }
 return key;
}
std::string restoreChannelFromMetadata(const json& metadata){
 auto channel=channelFromSavedMetadata(metadata,root,workspaceScope);auto key=str(channel,"id");
 {
  std::lock_guard lock(mutex);snapshot();auto next=doc;
  for(auto& c:next["channels"])if(str(c,"id")==key)throw std::runtime_error("같은 채널이 이미 있습니다. 기존 채널은 변경하지 않았습니다.");
  if(channelInTrash(next,key))throw std::runtime_error("휴지통에 원본 채널이 있습니다. 휴지통에서 복구하세요.");
  next["channels"].push_back(channel);auto serialized=next.dump(2);atomicWrite(root/"config/channels.json",serialized);doc=std::move(next);lastDoc=serialized;
 }
 return key;
}
