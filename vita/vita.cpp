#include <cstdint>
int mobileMain(int,char**);
int androidInput(){return -1;}
int androidTarget(){return -1;}
bool androidFrame(const uint8_t*,const int16_t*,int){return false;}
int main(int n,char** v){return mobileMain(n,v);}
