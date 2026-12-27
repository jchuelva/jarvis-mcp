#include <cassert>
#include <string>
#include <iostream>
#include <stdexcept>
#include <cstdint>
static int64_t tick=0;
int64_t esp_timer_get_time(){tick+=4000000;return tick;}
namespace jarvis {
namespace cinema {inline std::string clean(std::string s,size_t n){if(s.size()>n)s.resize(n);return s;} inline std::string url_encode(const std::string& s){std::string r;for(char c:s)r+=c==' '?"%20":std::string(1,c);return r;}}
std::string url;
std::string fixture="<nlmSearchResult><list><document rank=\"0\" url=\"https://medlineplus.gov/spanish/heartburn.html\"><content name=\"title\"><span class=\"qt0\">Acidez</span> estomacal</content><content name=\"FullSummary\"><p>Texto sanitario ficticio de prueba. &amp; fuente.</p></content></document></list></nlmSearchResult>";
inline std::string get(const std::string& u,size_t n,bool){assert(n==48000);url=u;return fixture;}
}
#include "../../firmware/jarvis_health.h"
int main(){using namespace jarvis::health;
 auto r=lookup("ardentía");assert(jarvis::url.find("acidez%20estomacal")!=std::string::npos);assert(r.find("Acidez estomacal")!=std::string::npos);assert(r.find("MedlinePlus.gov")!=std::string::npos);assert(r.find("<span")==std::string::npos);assert(r.find("NO diagnóstico")!=std::string::npos);
 assert(trusted_url("https://medlineplus.gov/spanish/heartburn.html"));assert(!trusted_url("https://medlineplus.gov.evil.test/spanish/heartburn.html"));assert(!trusted_url("https://medlineplus.gov/spanish/../foo"));assert(!trusted_url("http://medlineplus.gov/spanish/heartburn.html"));
 auto fail=[](auto f){try{f();assert(false);}catch(const std::runtime_error&) {}};
 fail([]{parse("<document>");}); fail([]{parse("<nlmSearchResult><list></list></nlmSearchResult>");}); fail([]{lookup("persona@example.com");});fail([]{lookup(std::string(101,'x'));});
 assert(plain("<p>A &lt;b&gt;B&lt;/b&gt; &amp; C</p>",100)=="A B & C");
 std::cout<<"Health source parsing, generic query, limits, attribution, untrusted URL and missing result: OK\n";
}
