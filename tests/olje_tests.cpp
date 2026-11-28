#include "orbit/olje.hpp"
#include <cassert>
#include <string>

int main(){
    std::string canonical,error;
    const std::string source=R"({"name":"ORBIT","count":9.3,"active":true,"array":[1,"x"],"nested":{"ok":false},"unicode":"\uD83D\uDE80"})";
    assert(orbit::olje::valid(source,&error));assert(orbit::olje::parse(source,canonical,&error));
    std::string text;double number=0;bool flag=true;
    assert(orbit::olje::getString(canonical,"name",text,&error)&&text=="ORBIT");
    assert(orbit::olje::getNumber(canonical,"count",number,&error)&&number==9.3);
    assert(orbit::olje::getBool(canonical,"active",flag,&error)&&flag);
    assert(orbit::olje::getArray(canonical,"array",text,&error)&&text=="[1.0,\"x\"]");
    assert(orbit::olje::getObject(canonical,"nested",text,&error)&&text=="{\"ok\":false}");
    assert(orbit::olje::getString(canonical,"unicode",text,&error)&&text=="\xF0\x9F\x9A\x80");
    std::string changed;assert(orbit::olje::set(canonical,"active","false",changed,&error));
    assert(orbit::olje::getBool(changed,"active",flag,&error)&&!flag);
    std::string removed;assert(orbit::olje::remove(changed,"name",removed,&error));
    assert(!orbit::olje::getString(removed,"name",text,&error));
    assert(!orbit::olje::valid("{\"duplicate\":1,\"duplicate\":2}",&error));
    assert(!orbit::olje::valid("01",&error));
    assert(!orbit::olje::valid("[1,]",&error));
    assert(!orbit::olje::valid("\"\\uD800\"",&error));
    assert(orbit::olje::escape("a\nb")=="a\\nb");
    return 0;
}
