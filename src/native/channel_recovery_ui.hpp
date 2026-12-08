// App members.
void recoverDeletedChannelMenu(){
 if(accountWorkspaceBusy()||copyMigrationBusy||syncRunning){MessageBoxW(hwnd,L"진행 중인 작업이 끝난 뒤 복구해 주세요.",L"채널 복구",MB_OK);return;}
 save();HMENU menu=CreatePopupMenu();std::vector<std::string> tokens;
 auto trash=store->doc.value("channel_trash",json::array());
 if(trash.is_array())for(auto it=trash.rbegin();it!=trash.rend();++it){
  if(!it->is_object()||str(*it,"scope")!=store->workspaceScope||!it->contains("channel")||!(*it)["channel"].is_object())continue;
  auto label=wide(str((*it)["channel"],"name","이름 없는 채널"));
  if(it->contains("deleted_at")&&(*it)["deleted_at"].is_number()){
   time_t t=(*it)["deleted_at"].get<time_t>();tm lt{};wchar_t date[32]{};
   if(!localtime_s(&lt,&t)){wcsftime(date,32,L"%m/%d %H:%M",&lt);label+=L" · "+std::wstring(date);}
  }
  // Prevent channel names containing '&' from becoming menu accelerators.
  for(size_t at=0;(at=label.find(L'&',at))!=std::wstring::npos;at+=2)label.insert(at,1,L'&');
  tokens.push_back(str(*it,"token"));AppendMenuW(menu,MF_STRING,UINT_PTR(tokens.size()),label.c_str());
 }
 if(tokens.empty())AppendMenuW(menu,MF_GRAYED,0,L"휴지통이 비어 있습니다");
 AppendMenuW(menu,MF_SEPARATOR,0,nullptr);AppendMenuW(menu,MF_STRING,60000,L"저장된 이미지에서 채널 복구…");
 POINT p;GetCursorPos(&p);int command=TrackPopupMenu(menu,TPM_RETURNCMD|TPM_NONOTIFY,p.x,p.y,0,hwnd,nullptr);DestroyMenu(menu);
 if(!command)return;std::string key;
 auto ready=[&]{if(accountWorkspaceBusy()||copyMigrationBusy||syncRunning)throw std::runtime_error("진행 중인 작업이 끝난 뒤 복구해 주세요.");};
 if(command==60000){
  auto file=fileDialog(hwnd,false,L"생성한 이미지\0*.png;*.jpg;*.jpeg;*.webp\0\0");if(file.empty())return;
  auto metadata=readJson(imageMetadataPath(fs::path(file)));
  if(MessageBoxW(hwnd,L"이 이미지의 마지막 생성 기록으로 채널을 복구할까요? 생성 이후의 수정 내용은 포함되지 않습니다.",L"채널 복구",MB_YESNO)!=IDYES)return;
  ready();key=store->restoreChannelFromMetadata(metadata);
 }else if(command>0&&size_t(command)<=tokens.size()){ready();key=store->restoreDeletedChannel(tokens[command-1]);}
 if(key.empty())return;
 loadSyncState();auto& hidden=syncState["hidden"];if(hidden.is_array())hidden.erase(std::remove(hidden.begin(),hidden.end(),json(key)),hidden.end());
 for(auto name:{"meta","synced"})if(syncState.contains(name)&&syncState[name].is_object())syncState[name].erase(key);
 saveSyncState();syncForce=true;switchProject(key);status=L"채널을 복구했습니다.";
}
