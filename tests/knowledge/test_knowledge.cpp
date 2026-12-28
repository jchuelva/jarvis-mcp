#include <cassert>
#include <string>
#include <stdexcept>
#include <iostream>
namespace jarvis {
namespace cinema {
inline std::string clean(std::string s,size_t n){if(s.size()>n)s.resize(n);return s;}
inline std::string url_encode(const std::string& s){std::string r;for(char c:s)r+=c==' '?"%20":std::string(1,c);return r;}
}
std::string body;
std::string url;
inline std::string get(const std::string& u,size_t n,bool){assert(body.size()<n);url=u;return body;}
}
#include "../../firmware/jarvis_knowledge.h"
int main(){
    using namespace jarvis::knowledge;
    auto fail=[](auto f){try{f();assert(false);}catch(const std::runtime_error&){}};
    jarvis::body=R"({"query":{"pages":[{"pageid":123,"title":"Ejemplo","extract":"Texto ficticio","pageprops":{"wikibase_item":"Q123"}},{"pageid":234,"title":"Ambigüedad","pageprops":{"disambiguation":""}}]}})";
    auto w=wikipedia("tema de prueba");
    assert(w.find("tema%20de%20prueba")==std::string::npos);
    assert(jarvis::url.find("tema%20de%20prueba")!=std::string::npos);
    assert(w.find("https://es.wikipedia.org/?curid=123")!=std::string::npos);
    assert(w.find("Q123")!=std::string::npos);
    assert(w.find("desambiguación")!=std::string::npos);
    jarvis::body=R"({"search":[{"id":"Q29","label":"España","description":"País"},{"id":"not-an-id","label":"Malo"}]})";
    auto e=entities("España");assert(e.find("Q29")!=std::string::npos);assert(e.find("Malo")==std::string::npos);
    jarvis::body=R"({"claims":{"P36":[{"rank":"preferred","mainsnak":{"snaktype":"value","datavalue":{"type":"wikibase-entityid","value":{"id":"Q2807"}}}},{"rank":"deprecated","mainsnak":{"snaktype":"value","datavalue":{"type":"string","value":"Obsoleto"}}},{"rank":"normal","mainsnak":{"snaktype":"novalue"}}]}})";
    auto f=facts("Q29","P36");assert(jarvis::url.find("maxlag")==std::string::npos);assert(f.find("Q2807")!=std::string::npos);assert(f.find("Obsoleto")==std::string::npos);
    fail([]{facts("Q29&x=3","P36");});fail([]{facts("Q29","Q36");});fail([]{wikipedia("https://example.com");});
    jarvis::body=R"({"error":{"code":"maxlag"}})"; fail([]{wikipedia("Cervantes");});
    jarvis::body=R"({"query":{"pages":[]}})";fail([]{wikipedia("Cervantes");});
    jarvis::body="{bad";fail([]{entities("test");});
    jarvis::body=R"({"error":{"code":"maxlag"}})";fail([]{entities("test");});
    jarvis::body=R"({"error":{"code":"ratelimited"}})";fail([]{facts("Q29","P36");});
    jarvis::body=R"({"search":[]})";fail([]{entities("test");});
    jarvis::body=R"({"wrong":[]})";fail([]{entities("test");});
    jarvis::body=R"({"claims":{}})";fail([]{facts("Q29","P36");});
    jarvis::body=R"({"claims":{"P36":[{"rank":"preferred","mainsnak":{"snaktype":"novalue"}},{"rank":"normal","mainsnak":{"snaktype":"value","datavalue":{"type":"string","value":"No usar"}}}]}})";fail([]{facts("Q29","P36");});
    std::cout<<"Knowledge tests: query encoding, attribution, disambiguation, claims/rank, invalid ID, error/empty JSON: OK\n";
}
