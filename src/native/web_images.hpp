#pragma once
// 웹 화면에 보낼 갤러리 이미지를 UI 스레드 밖에서 읽고 썸네일을 만드는 작업 스레드. 결과는 take() 로 UI 스레드가 가져간다.
#include "graphics.hpp"
#include <deque>
namespace snuw{
class WebImageWorker{
public:
 struct Result{uint64_t id;std::string bytes;std::wstring mime;};
 ~WebImageWorker(){stop();}
 void add(uint64_t id,fs::path path,bool thumb,std::function<void()> ready){std::lock_guard lock(mutex);notify=std::move(ready);pending.push_back({id,std::move(path),thumb});if(!worker.joinable())worker=std::thread([this]{run();});cv.notify_one();}
 std::deque<Result> take(){std::lock_guard lock(mutex);std::deque<Result> out;out.swap(done);return out;}
 void stop(){{std::lock_guard lock(mutex);closing=true;pending.clear();}cv.notify_one();if(worker.joinable())worker.join();}
private:
 struct Job{uint64_t id;fs::path path;bool thumb;};
 std::mutex mutex;std::condition_variable cv;std::deque<Job> pending;std::deque<Result> done;std::function<void()> notify;bool closing=false;std::thread worker;
 static std::string png(IWICImagingFactory* wic,const fs::path& path){
  Com<IWICBitmapDecoder> decoder;check(wic->CreateDecoderFromFilename(extendedWindowsPath(path).c_str(),nullptr,GENERIC_READ,WICDecodeMetadataCacheOnDemand,&decoder),"decode");Com<IWICBitmapFrameDecode> frame;check(decoder->GetFrame(0,&frame),"frame");UINT w=0,h=0;frame->GetSize(&w,&h);if(!w||!h||uint64_t(w)*h>100000000)throw std::runtime_error("size");
  float scale=std::min(1.f,320.f/std::max(w,h));UINT tw=std::max(1u,UINT(w*scale)),th=std::max(1u,UINT(h*scale));Com<IWICBitmapScaler> scaled;check(wic->CreateBitmapScaler(&scaled),"scaler");check(scaled->Initialize(frame.Get(),tw,th,WICBitmapInterpolationModeFant),"scale");Com<IWICFormatConverter> converted;check(wic->CreateFormatConverter(&converted),"converter");check(converted->Initialize(scaled.Get(),GUID_WICPixelFormat32bppBGRA,WICBitmapDitherTypeNone,nullptr,0,WICBitmapPaletteTypeCustom),"convert");
  Com<IStream> stream;check(CreateStreamOnHGlobal(nullptr,TRUE,&stream),"stream");Com<IWICBitmapEncoder> encoder;check(wic->CreateEncoder(GUID_ContainerFormatPng,nullptr,&encoder),"encoder");check(encoder->Initialize(stream.Get(),WICBitmapEncoderNoCache),"encoder init");Com<IWICBitmapFrameEncode> out;check(encoder->CreateNewFrame(&out,nullptr),"new frame");check(out->Initialize(nullptr),"frame init");check(out->SetSize(tw,th),"frame size");WICPixelFormatGUID format=GUID_WICPixelFormat32bppBGRA;check(out->SetPixelFormat(&format),"format");check(out->WriteSource(converted.Get(),nullptr),"write");check(out->Commit(),"commit");check(encoder->Commit(),"commit");
  STATSTG stat{};check(stream->Stat(&stat,STATFLAG_NONAME),"stat");std::string bytes(size_t(stat.cbSize.QuadPart),'\0');LARGE_INTEGER zero{};stream->Seek(zero,STREAM_SEEK_SET,nullptr);ULONG read=0;check(stream->Read(bytes.data(),ULONG(bytes.size()),&read),"read");bytes.resize(read);return bytes;}
 void run(){CoInitializeEx(nullptr,COINIT_MULTITHREADED);{Com<IWICImagingFactory> wic;CoCreateInstance(CLSID_WICImagingFactory,nullptr,CLSCTX_INPROC_SERVER,IID_PPV_ARGS(&wic));
  for(;;){Job job;{std::unique_lock lock(mutex);cv.wait(lock,[&]{return closing||!pending.empty();});if(closing)break;job=std::move(pending.front());pending.pop_front();}
   Result result{job.id,{},L"image/png"};try{if(job.thumb){if(wic)result.bytes=png(wic.Get(),job.path);}else{result.bytes=readFile(job.path);auto ext=job.path.extension().wstring();std::transform(ext.begin(),ext.end(),ext.begin(),::towlower);if(ext!=L".png")result.mime=ext==L".webp"?L"image/webp":L"image/jpeg";}}catch(...){result.bytes.clear();}
   std::function<void()> ready;{std::lock_guard lock(mutex);done.push_back(std::move(result));ready=notify;}if(ready)ready();}}
  CoUninitialize();}
};
}
