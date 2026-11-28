#include "orbit/olje.hpp"
#include <charconv>
#include <cstdio>
#include <cstdlib>
#include <cmath>
#include <cstdint>
#include <iomanip>
#include <limits>
#include <sstream>
#include <string_view>
#include <utility>
#include <variant>
#include <vector>

namespace orbit::olje {
namespace {
struct Json;
using Array = std::vector<Json>;
using Object = std::vector<std::pair<std::string, Json>>;
struct Json { std::variant<std::nullptr_t, bool, double, std::string, Array, Object> value{nullptr}; };
class Parser {
public:
 explicit Parser(std::string_view s):s_(s){}
 bool parse(Json& out, std::string& error){ skip(); if(!value(out,error))return false; skip(); if(p_!=s_.size())return fail(error,"unexpected characters after JSON value"); return true; }
private:
 std::string_view s_; std::size_t p_{0};
 void skip(){while(p_<s_.size()&&(s_[p_]==' '||s_[p_]=='\t'||s_[p_]=='\r'||s_[p_]=='\n'))++p_;}
 bool fail(std::string& e,const char* m){e=std::string(m)+" at byte "+std::to_string(p_);return false;}
 bool take(char c){if(p_<s_.size()&&s_[p_]==c){++p_;return true;}return false;}
 static void utf8(std::string& o,std::uint32_t c){if(c<=0x7f)o.push_back(char(c));else if(c<=0x7ff){o.push_back(char(0xc0|(c>>6)));o.push_back(char(0x80|(c&63)));}else if(c<=0xffff){o.push_back(char(0xe0|(c>>12)));o.push_back(char(0x80|((c>>6)&63)));o.push_back(char(0x80|(c&63)));}else{o.push_back(char(0xf0|(c>>18)));o.push_back(char(0x80|((c>>12)&63)));o.push_back(char(0x80|((c>>6)&63)));o.push_back(char(0x80|(c&63)));}}
 bool hex4(std::uint32_t& x){x=0;for(int i=0;i<4;++i){if(p_>=s_.size())return false;char c=s_[p_++];x<<=4;if(c>='0'&&c<='9')x|=c-'0';else if(c>='a'&&c<='f')x|=c-'a'+10;else if(c>='A'&&c<='F')x|=c-'A'+10;else return false;}return true;}
 bool string(std::string& out,std::string& e){if(!take('"'))return fail(e,"expected string");while(p_<s_.size()){unsigned char c=static_cast<unsigned char>(s_[p_++]);if(c=='"')return true;if(c<0x20)return fail(e,"unescaped control character in string");if(c!='\\'){out.push_back(char(c));continue;}if(p_>=s_.size())return fail(e,"incomplete escape");char q=s_[p_++];switch(q){case '"':out+='"';break;case '\\':out+='\\';break;case '/':out+='/';break;case 'b':out+='\b';break;case 'f':out+='\f';break;case 'n':out+='\n';break;case 'r':out+='\r';break;case 't':out+='\t';break;case 'u':{std::uint32_t cp;if(!hex4(cp))return fail(e,"invalid unicode escape");if(cp>=0xd800&&cp<=0xdbff){if(p_+2>s_.size()||s_[p_]!='\\'||s_[p_+1]!='u')return fail(e,"missing low surrogate");p_+=2;std::uint32_t lo;if(!hex4(lo)||lo<0xdc00||lo>0xdfff)return fail(e,"invalid low surrogate");cp=0x10000+((cp-0xd800)<<10)+(lo-0xdc00);}else if(cp>=0xdc00&&cp<=0xdfff)return fail(e,"unexpected low surrogate");utf8(out,cp);break;}default:return fail(e,"invalid escape sequence");}}return fail(e,"unterminated string");}
 bool number(Json& out,std::string& e){auto start=p_;take('-');if(take('0')){if(p_<s_.size()&&s_[p_]>='0'&&s_[p_]<='9')return fail(e,"leading zero in number");}else{if(p_>=s_.size()||s_[p_]<'1'||s_[p_]>'9')return fail(e,"invalid number");while(p_<s_.size()&&s_[p_]>='0'&&s_[p_]<='9')++p_;}if(take('.')){auto d=p_;while(p_<s_.size()&&s_[p_]>='0'&&s_[p_]<='9')++p_;if(d==p_)return fail(e,"fraction requires digits");}if(p_<s_.size()&&(s_[p_]=='e'||s_[p_]=='E')){++p_;if(p_<s_.size()&&(s_[p_]=='+'||s_[p_]=='-'))++p_;auto d=p_;while(p_<s_.size()&&s_[p_]>='0'&&s_[p_]<='9')++p_;if(d==p_)return fail(e,"exponent requires digits");}std::string n(s_.substr(start,p_-start));char* end=nullptr;double v=std::strtod(n.c_str(),&end);if(!end||*end||!std::isfinite(v))return fail(e,"number is outside supported range");out.value=v;return true;}
 bool value(Json& out,std::string& e){skip();if(p_>=s_.size())return fail(e,"expected JSON value");char c=s_[p_];if(c=='"'){std::string v;if(!string(v,e))return false;out.value=std::move(v);return true;}if(c=='{' ){++p_;Object o;skip();if(take('}')){out.value=std::move(o);return true;}for(;;){skip();std::string k;if(!string(k,e))return false;skip();if(!take(':'))return fail(e,"expected ':' after object key");Json v;if(!value(v,e))return false;for(const auto& pair:o)if(pair.first==k)return fail(e,"duplicate object key");o.emplace_back(std::move(k),std::move(v));skip();if(take('}'))break;if(!take(','))return fail(e,"expected ',' or '}'");}out.value=std::move(o);return true;}if(c=='['){++p_;Array a;skip();if(take(']')){out.value=std::move(a);return true;}for(;;){Json v;if(!value(v,e))return false;a.push_back(std::move(v));skip();if(take(']'))break;if(!take(','))return fail(e,"expected ',' or ']'");}out.value=std::move(a);return true;}if(s_.substr(p_,4)=="true"){p_+=4;out.value=true;return true;}if(s_.substr(p_,5)=="false"){p_+=5;out.value=false;return true;}if(s_.substr(p_,4)=="null"){p_+=4;out.value=nullptr;return true;}if(c=='-'||(c>='0'&&c<='9'))return number(out,e);return fail(e,"invalid JSON value");}
};
std::string quote(const std::string& s){std::string o="\"";for(unsigned char c:s){switch(c){case '"':o+="\\\"";break;case '\\':o+="\\\\";break;case '\b':o+="\\b";break;case '\f':o+="\\f";break;case '\n':o+="\\n";break;case '\r':o+="\\r";break;case '\t':o+="\\t";break;default:if(c<0x20){char b[7];std::snprintf(b,sizeof(b),"\\u%04x",unsigned(c));o+=b;}else o+=char(c);}}o+='"';return o;}
std::string dump(const Json& j){if(std::holds_alternative<std::nullptr_t>(j.value))return "null";if(auto p=std::get_if<bool>(&j.value))return *p?"true":"false";if(auto p=std::get_if<double>(&j.value)){char buffer[64];auto result=std::to_chars(buffer,buffer+sizeof(buffer),*p,std::chars_format::general);std::string v=result.ec==std::errc{}?std::string(buffer,result.ptr):std::string("0");if(v.find_first_of(".eE")==std::string::npos)v+=".0";return v;}if(auto p=std::get_if<std::string>(&j.value))return quote(*p);if(auto p=std::get_if<Array>(&j.value)){std::string o="[";for(std::size_t i=0;i<p->size();++i){if(i)o+=',';o+=dump((*p)[i]);}return o+']';}auto& obj=std::get<Object>(j.value);std::string o="{";for(std::size_t i=0;i<obj.size();++i){if(i)o+=',';o+=quote(obj[i].first)+":"+dump(obj[i].second);}return o+"}";}
bool load(const std::string& s,Json& j,std::string* error){std::string e;Parser p(s);if(!p.parse(j,e)){if(error)*error=e;return false;}if(error)error->clear();return true;}
Json* member(Json& j,const std::string& key){auto o=std::get_if<Object>(&j.value);if(!o)return nullptr;for(auto& kv:*o)if(kv.first==key)return &kv.second;return nullptr;}
}
bool valid(const std::string& s,std::string* e){Json j;return load(s,j,e);}
bool parse(const std::string& s,std::string& out,std::string* e){Json j;if(!load(s,j,e))return false;out=dump(j);return true;}
bool stringify(const std::string& s,std::string& out,std::string* e){return parse(s,out,e);}
bool getString(const std::string& s,const std::string& k,std::string& v,std::string* e){Json j;if(!load(s,j,e))return false;auto p=member(j,k);if(!p||!std::holds_alternative<std::string>(p->value)){if(e)*e="OLJE key '"+k+"' is missing or is not a string";return false;}v=std::get<std::string>(p->value);return true;}
bool getNumber(const std::string& s,const std::string& k,double& v,std::string* e){Json j;if(!load(s,j,e))return false;auto p=member(j,k);if(!p||!std::holds_alternative<double>(p->value)){if(e)*e="OLJE key '"+k+"' is missing or is not a number";return false;}v=std::get<double>(p->value);return true;}
bool getBool(const std::string& s,const std::string& k,bool& v,std::string* e){Json j;if(!load(s,j,e))return false;auto p=member(j,k);if(!p||!std::holds_alternative<bool>(p->value)){if(e)*e="OLJE key '"+k+"' is missing or is not a boolean";return false;}v=std::get<bool>(p->value);return true;}
bool getArray(const std::string& s,const std::string& k,std::string& v,std::string* e){Json j;if(!load(s,j,e))return false;auto p=member(j,k);if(!p||!std::holds_alternative<Array>(p->value)){if(e)*e="OLJE key '"+k+"' is missing or is not an array";return false;}v=dump(*p);return true;}
bool getObject(const std::string& s,const std::string& k,std::string& v,std::string* e){Json j;if(!load(s,j,e))return false;auto p=member(j,k);if(!p||!std::holds_alternative<Object>(p->value)){if(e)*e="OLJE key '"+k+"' is missing or is not an object";return false;}v=dump(*p);return true;}
bool set(const std::string& s,const std::string& k,const std::string& raw,std::string& out,std::string* e){Json root,val;if(!load(s,root,e)||!load(raw,val,e))return false;auto obj=std::get_if<Object>(&root.value);if(!obj){if(e)*e="olje_set expects a top-level JSON object";return false;}for(auto& kv:*obj)if(kv.first==k){kv.second=std::move(val);out=dump(root);return true;}obj->emplace_back(k,std::move(val));out=dump(root);return true;}
bool remove(const std::string& s,const std::string& k,std::string& out,std::string* e){Json root;if(!load(s,root,e))return false;auto obj=std::get_if<Object>(&root.value);if(!obj){if(e)*e="olje_remove expects a top-level JSON object";return false;}for(auto it=obj->begin();it!=obj->end();++it)if(it->first==k){obj->erase(it);break;}out=dump(root);return true;}
std::string escape(const std::string& s){return quote(s).substr(1,quote(s).size()-2);}
}
