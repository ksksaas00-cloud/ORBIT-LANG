#include "orbit/asset_engine.hpp"
#include <cmath>
#include <fstream>
#include <iomanip>
#include <limits>
#include <sstream>

namespace orbit {
namespace {
constexpr std::size_t MaxVertices = 100000;
constexpr std::size_t MaxTriangles = 200000;
bool finite3(double x,double y,double z){return std::isfinite(x)&&std::isfinite(y)&&std::isfinite(z);}
bool readAsset(const std::string& path, MeshAsset& out, std::string& error) {
    std::ifstream in(path); if(!in){error="cannot open asset file '" + path + "'";return false;}
    std::string magic; int version=0;
    if(!(in>>magic>>version) || magic!="ORBIT_ASSET" || version!=1){error="invalid or unsupported .orbasset header (expected ORBIT_ASSET 1)";return false;}
    std::string tag; std::size_t nv=0,nt=0;
    if(!(in>>tag>>std::quoted(out.name)) || tag!="NAME"){error="missing asset NAME";return false;}
    if(!(in>>tag>>out.red>>out.green>>out.blue) || tag!="COLOR" || out.red<0||out.red>255||out.green<0||out.green>255||out.blue<0||out.blue>255){error="invalid asset COLOR";return false;}
    if(!(in>>tag>>nv) || tag!="VERTICES" || nv>MaxVertices){error="invalid vertex count";return false;}
    out.vertices.clear(); out.vertices.reserve(nv);
    for(std::size_t i=0;i<nv;++i){AssetVertex v;if(!(in>>v.x>>v.y>>v.z)||!finite3(v.x,v.y,v.z)){error="invalid vertex data";return false;}out.vertices.push_back(v);}
    if(!(in>>tag>>nt) || tag!="TRIANGLES" || nt>MaxTriangles){error="invalid triangle count";return false;}
    out.triangles.clear();out.triangles.reserve(nt);
    for(std::size_t i=0;i<nt;++i){std::uint64_t a,b,c;if(!(in>>a>>b>>c)||a>=nv||b>=nv||c>=nv){error="triangle index is outside the vertex array";return false;}out.triangles.push_back({static_cast<std::uint32_t>(a),static_cast<std::uint32_t>(b),static_cast<std::uint32_t>(c)});}
    std::string extra;if(in>>extra){error="unexpected trailing data in asset file";return false;}
    return true;
}
}
std::int64_t AssetEngine::create(){auto id=nextAsset_++;assets_.emplace(id,MeshAsset{});return id;}
std::int64_t AssetEngine::clone(std::int64_t id,std::string& error){
    auto it=assets_.find(id);if(it==assets_.end()){error="unknown asset handle";return 0;}
    auto copy=it->second;auto next=nextAsset_++;assets_.emplace(next,std::move(copy));return next;
}
bool AssetEngine::clear(std::int64_t id,std::string& error){
    auto it=assets_.find(id);if(it==assets_.end()){error="unknown asset handle";return false;}
    it->second.vertices.clear();it->second.triangles.clear();return true;
}
bool AssetEngine::setVertex(std::int64_t id,std::int64_t index,double x,double y,double z,std::string& error){
    auto it=assets_.find(id);if(it==assets_.end()){error="unknown asset handle";return false;}
    if(index<0||static_cast<std::size_t>(index)>=it->second.vertices.size()){error="vertex index is out of range";return false;}
    if(!finite3(x,y,z)){error="vertex coordinates must be finite";return false;}
    it->second.vertices[static_cast<std::size_t>(index)]={x,y,z};return true;
}
std::int64_t AssetEngine::load(const std::string& path,std::string& error){MeshAsset a;if(!readAsset(path,a,error))return 0;auto id=nextAsset_++;assets_.emplace(id,std::move(a));return id;}
bool AssetEngine::save(std::int64_t id,const std::string& path,std::string& error)const{
    auto it=assets_.find(id);if(it==assets_.end()){error="unknown asset handle";return false;}
    const auto& a=it->second;std::ofstream out(path,std::ios::trunc);if(!out){error="cannot create asset file";return false;}
    out<<"ORBIT_ASSET 1\nNAME "<<std::quoted(a.name)<<"\nCOLOR "<<a.red<<' '<<a.green<<' '<<a.blue<<"\nVERTICES "<<a.vertices.size()<<'\n'<<std::setprecision(17);
    for(auto& v:a.vertices)out<<v.x<<' '<<v.y<<' '<<v.z<<'\n';
    out<<"TRIANGLES "<<a.triangles.size()<<'\n';for(auto& t:a.triangles)out<<t.a<<' '<<t.b<<' '<<t.c<<'\n';
    if(!out){error="failed while writing asset file";return false;}return true;
}
bool AssetEngine::validate(const std::string& path,std::string& error)const{MeshAsset a;return readAsset(path,a,error);}
bool AssetEngine::addVertex(std::int64_t id,double x,double y,double z,std::string& error){auto it=assets_.find(id);if(it==assets_.end()){error="unknown asset handle";return false;}if(!finite3(x,y,z)){error="vertex coordinates must be finite";return false;}if(it->second.vertices.size()>=MaxVertices){error="asset vertex limit reached";return false;}it->second.vertices.push_back({x,y,z});return true;}
bool AssetEngine::addTriangle(std::int64_t id,std::int64_t a,std::int64_t b,std::int64_t c,std::string& error){auto it=assets_.find(id);if(it==assets_.end()){error="unknown asset handle";return false;}auto n=static_cast<std::int64_t>(it->second.vertices.size());if(a<0||b<0||c<0||a>=n||b>=n||c>=n){error="triangle vertex index is out of range";return false;}if(it->second.triangles.size()>=MaxTriangles){error="asset triangle limit reached";return false;}it->second.triangles.push_back({static_cast<std::uint32_t>(a),static_cast<std::uint32_t>(b),static_cast<std::uint32_t>(c)});return true;}
bool AssetEngine::setColor(std::int64_t id,int r,int g,int b,std::string& error){auto it=assets_.find(id);if(it==assets_.end()){error="unknown asset handle";return false;}if(r<0||r>255||g<0||g>255||b<0||b>255){error="color channels must be in range 0..255";return false;}it->second.red=r;it->second.green=g;it->second.blue=b;return true;}
bool AssetEngine::setName(std::int64_t id,const std::string& name,std::string& error){auto it=assets_.find(id);if(it==assets_.end()){error="unknown asset handle";return false;}if(name.empty()||name.size()>128){error="asset name must contain 1..128 characters";return false;}it->second.name=name;return true;}
std::int64_t AssetEngine::spawn(std::int64_t id,double x,double y,double z,std::string& error){if(!assets_.contains(id)){error="unknown asset handle";return 0;}if(!finite3(x,y,z)){error="instance position must be finite";return 0;}auto n=nextInstance_++;instances_.emplace(n,AssetInstance{id,x,y,z});return n;}
bool AssetEngine::setPosition(std::int64_t id,double x,double y,double z,std::string& e){auto i=instances_.find(id);if(i==instances_.end()){e="unknown instance handle";return false;}if(!finite3(x,y,z)){e="position must be finite";return false;}i->second.x=x;i->second.y=y;i->second.z=z;return true;}
bool AssetEngine::setRotation(std::int64_t id,double x,double y,double z,std::string& e){auto i=instances_.find(id);if(i==instances_.end()){e="unknown instance handle";return false;}if(!finite3(x,y,z)){e="rotation must be finite";return false;}i->second.rx=x;i->second.ry=y;i->second.rz=z;return true;}
bool AssetEngine::setScale(std::int64_t id,double x,double y,double z,std::string& e){auto i=instances_.find(id);if(i==instances_.end()){e="unknown instance handle";return false;}if(!finite3(x,y,z)||x==0||y==0||z==0){e="scale must be finite and non-zero";return false;}i->second.sx=x;i->second.sy=y;i->second.sz=z;return true;}
bool AssetEngine::setVisible(std::int64_t id,bool v,std::string& e){auto i=instances_.find(id);if(i==instances_.end()){e="unknown instance handle";return false;}i->second.visible=v;return true;}
bool AssetEngine::remove(std::int64_t id,std::string& e){if(!instances_.erase(id)){e="unknown instance handle";return false;}return true;}
bool AssetEngine::unload(std::int64_t id,std::string& e){for(auto& [_,v]:instances_)if(v.asset==id){e="cannot unload an asset while instances still reference it";return false;}if(!assets_.erase(id)){e="unknown asset handle";return false;}return true;}
std::size_t AssetEngine::vertexCount(std::int64_t id)const{auto i=assets_.find(id);return i==assets_.end()?0:i->second.vertices.size();}
std::size_t AssetEngine::triangleCount(std::int64_t id)const{auto i=assets_.find(id);return i==assets_.end()?0:i->second.triangles.size();}
const MeshAsset* AssetEngine::getAsset(std::int64_t id)const{auto i=assets_.find(id);return i==assets_.end()?nullptr:&i->second;}
const AssetInstance* AssetEngine::getInstance(std::int64_t id)const{auto i=instances_.find(id);return i==instances_.end()?nullptr:&i->second;}
std::size_t AssetEngine::totalVertexCount() const {
    std::size_t total = 0;
    for (const auto& [_, asset] : assets_) total += asset.vertices.size();
    return total;
}
std::size_t AssetEngine::totalTriangleCount() const {
    std::size_t total = 0;
    for (const auto& [_, asset] : assets_) total += asset.triangles.size();
    return total;
}
std::size_t AssetEngine::estimatedMemoryBytes() const {
    std::size_t total = assets_.bucket_count() * sizeof(void*) +
                        instances_.bucket_count() * sizeof(void*);
    for (const auto& [_, asset] : assets_) {
        total += sizeof(MeshAsset) + asset.name.capacity() +
                 asset.vertices.capacity() * sizeof(AssetVertex) +
                 asset.triangles.capacity() * sizeof(AssetTriangle);
    }
    total += instances_.size() * sizeof(AssetInstance);
    return total;
}

}
