#pragma once
#include <memory>
#include <string>
#include <cstring>
struct FakeHttp {
 std::string payload; size_t off=0;
 void SetTimeout(int){} void SetHeader(const char*,const char*){}
 bool Open(const char*,const std::string& u){
  if(u.find("open-meteo")!=std::string::npos) payload="{\"current\":{\"temperature_2m\":15}}";
  else payload="<rss><item><title>A &amp; B - Medio</title><pubDate>today</pubDate></item></rss>";
  return true;
 }
 int GetStatusCode(){return 200;}
 int Read(char* b,size_t n){auto k=std::min(n,payload.size()-off);memcpy(b,payload.data()+off,k);off+=k;return k;}
 void Close(){}
};
struct FakeNetwork {std::unique_ptr<FakeHttp> CreateHttp(int){return std::make_unique<FakeHttp>();}};
struct AudioCodec {int v=50; float gain=18; float input_gain(){return gain;} void SetInputGain(float g){gain=g;} int output_volume(){return v;} void SetOutputVolume(int x){v=x;}};
struct Board {static Board& GetInstance(){static Board b;return b;}
 FakeNetwork n;AudioCodec c; FakeNetwork* GetNetwork(){return &n;} AudioCodec* GetAudioCodec(){return &c;}};
