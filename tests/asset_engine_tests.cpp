#include "orbit/asset_engine.hpp"
#include <cassert>
#include <cmath>
#include <filesystem>
#include <iostream>
#include <fstream>
#include <limits>
int main(){
    using namespace orbit;
    AssetEngine e; std::string error;
    auto a=e.create(); assert(a>0);
    assert(e.addVertex(a,-1,-1,0,error)); assert(e.addVertex(a,1,-1,0,error));
    assert(e.addVertex(a,0,1,0,error)); assert(e.addTriangle(a,0,1,2,error));
    assert(e.setColor(a,30,120,240,error)); assert(e.setName(a,"triangle",error));
    assert(e.vertexCount(a)==3 && e.triangleCount(a)==1);
    auto clone=e.clone(a,error); assert(clone>0 && clone!=a);
    assert(e.vertexCount(clone)==3 && e.triangleCount(clone)==1);
    assert(e.setVertex(clone,1,2,-1,0,error));
    assert(e.getAsset(a)->vertices[1].x==1.0);
    assert(e.getAsset(clone)->vertices[1].x==2.0);
    assert(!e.setVertex(clone,99,0,0,0,error));
    assert(!e.setVertex(clone,0,std::numeric_limits<double>::infinity(),0,0,error));
    assert(!e.addTriangle(a,0,1,3,error));
    const auto path=(std::filesystem::temp_directory_path()/"orbit_asset_engine_test.orbasset").string();
    assert(e.save(a,path,error)); assert(e.validate(path,error));
    auto loaded=e.load(path,error); assert(loaded>0);
    auto inst=e.spawn(loaded,2,3,4,error); assert(inst>0);
    assert(e.instanceCount()==1 && e.assetCount()==3);
    assert(e.setPosition(inst,5,6,7,error)); assert(e.setRotation(inst,0,90,0,error));
    assert(e.setScale(inst,2,2,2,error)); assert(e.setVisible(inst,false,error));
    auto* view=e.getInstance(inst); assert(view && !view->visible && view->x==5 && view->sy==2);
    assert(!e.unload(loaded,error));
    assert(e.remove(inst,error)); assert(e.unload(loaded,error));
    assert(e.assetCount()==2 && e.instanceCount()==0);
    assert(e.clear(clone,error));
    assert(e.vertexCount(clone)==0 && e.triangleCount(clone)==0);
    assert(e.getAsset(clone)->name=="triangle");
    assert(e.addVertex(clone,0,0,0,error));
    assert(e.vertexCount(clone)==1);
    const auto badPath=(std::filesystem::temp_directory_path()/"orbit_asset_engine_bad.orbasset").string();
    { std::ofstream bad(badPath); bad << "ORBIT_ASSET 99\n"; }
    assert(!e.validate(badPath,error));
    std::filesystem::remove(badPath);
    std::filesystem::remove(path);
    std::cout<<"ORBIT ASSET ENGINE tests passed\n";
}
