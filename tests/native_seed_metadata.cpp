#include "seed_metadata.hpp"
#include <iostream>
int main(){try{
 using namespace snuw;
 if(imageRecordedSeed(json{{"settings",{{"seed","-1"}}},{"result",{{"seed",123456}}}})!="123456")throw std::runtime_error("Actual result seed was not preferred");
 if(imageRecordedSeed(json{{"settings",{{"seed","-1"}}}}))throw std::runtime_error("Random placeholder treated as a real seed");
 if(imageRecordedSeed(json{{"settings",{{"seed","45"}}}})!="45")throw std::runtime_error("Legacy fixed seed missing");
 if(recordedSeed("9223372036854775807")!="9223372036854775807"||recordedSeed(0)!="0")throw std::runtime_error("Seed boundary lost precision");
 for(auto value:{json(true),json(1.5),json("12x"),json("-2"),json("9223372036854775808"),json(nullptr)})if(recordedSeed(value))throw std::runtime_error("Malformed seed accepted");
 if(imageRecordedSeed(json{{"result",{{"seed","invalid"}}},{"settings",{{"seed","55"}}}}))throw std::runtime_error("Invalid result seed silently fell back to settings");
 std::cout<<"Actual/random/legacy seed extraction and exact integer limits passed\n";return 0;
 }catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}
