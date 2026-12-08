#pragma once
// Included after the state and storyboard definitions in model.hpp.
namespace snuw {
inline void stripRecoveryCredentials(json& value){
 if(value.is_array()){for(auto& item:value)stripRecoveryCredentials(item);return;}
 if(!value.is_object())return;
 value.erase("api_key");value.erase("caption_api_key");
 for(auto it=value.begin();it!=value.end();++it){
  if(it.key()=="settings"&&it.value().is_object())for(auto& key:globalKeys)it.value().erase(key);
  stripRecoveryCredentials(it.value());
 }
}
inline json checkedRecoveryChannel(json channel){
 if(!channel.is_object()||!boardId(str(channel,"id"))||str(channel,"name").empty()||!channel.contains("state")||!channel["state"].is_object())throw std::runtime_error("복구할 채널 정보가 손상되었습니다.");
 auto& state=channel["state"];
 for(auto key:{"settings","drafts","project"})if(!state.contains(key)||!state[key].is_object())throw std::runtime_error("복구할 채널 설정이 손상되었습니다.");
 if(!state.contains("negative")||!state["negative"].is_string())throw std::runtime_error("복구할 제외 프롬프트가 손상되었습니다.");
 validatePanelSnapshot(panelSnapshot(state));
 if(channel.contains("storyboard"))validateStoryboard(channel["storyboard"]);
 stripRecoveryCredentials(channel);return channel;
}
inline bool channelInTrash(const json& doc,const std::string& key){
 auto it=doc.find("channel_trash");if(it==doc.end()||!it->is_array())return false;
 for(auto& entry:*it)if(entry.is_object()&&entry.contains("channel")&&entry["channel"].is_object()&&str(entry["channel"],"id")==key)return true;
 return false;
}
inline json channelFromSavedMetadata(const json& metadata,const fs::path& root,const std::string& scope){
 if(!metadata.is_object()||!metadata.contains("settings")||!metadata["settings"].is_object())throw std::runtime_error("이미지의 생성 기록을 읽을 수 없습니다.");
 auto cfg=metadata["settings"];auto key=str(cfg,"channel_id"),name=str(cfg,"channel_name");
 if(scope.empty()||str(cfg,"_local_account_scope")!=scope)throw std::runtime_error("현재 계정의 생성 기록만 복구할 수 있습니다.");
 if(!boardId(key)||name.empty())throw std::runtime_error("생성 기록에 채널 정보가 없습니다.");
 auto state=newState(defaults(root));state["settings"].update(cfg);
 state["settings"]["output"]=utf8((root/"generated"/key).wstring());
 if(metadata.contains("project"))state["project"]=metadata["project"];
 if(metadata.contains("drafts"))state["drafts"]=metadata["drafts"];
 else if(state["project"].is_object())state["drafts"]=state["project"].value("prompt_sections",json::object());
 state["negative"]=metadata.value("negative",json(""));
 if(metadata.contains("entity_expectations"))state["_entity_expectations"]=metadata["entity_expectations"];
 return checkedRecoveryChannel({{"id",key},{"name",name},{"pinned",false},{"folder_id",""},{"state",state}});
}
}
