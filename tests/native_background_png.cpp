#include "api.hpp"
#include <iostream>
int main(int argc,char** argv){if(argc!=3)return 2;CoInitializeEx(nullptr,COINIT_MULTITHREADED);try{
 snuw::saveImage(snuw::fs::path(argv[2]),snuw::readFile(snuw::fs::path(argv[1])));
 CoUninitialize();std::cout<<"PNG saved through the client WIC pipeline\n";return 0;
 }catch(const std::exception& e){CoUninitialize();std::cerr<<e.what()<<'\n';return 1;}}
