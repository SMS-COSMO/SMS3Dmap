#define NO_RENDER 1
#define SMS_IOS 1
#include <algorithm>
#include <cassert>
#include <cstdint>
#include <cstdio>
#include <format>
#include <functional>
#include <iomanip>
#include <iostream>
#include <set>
#include <vector>
#include "NAVIGATION.h"
#include "FrameBudget.h"

extern "C" bool SMS3DCopyTextToClipboard(const char*) {std::abort();}
extern "C" const char* SMS3DGetTextFromClipboard() {std::abort();}

// Standalone Windows bake. No user save files or graphics context are required.
int main() try {
    static_assert(sizeof(GPUFace)==20 && offsetof(GPUFace,face)==19);
    g_path="map";
    g_epath="map";
    init_nav_block_rules();
    for(int i=1,pass; i<int(BlockType::COUNT); ++i) {
        if(!(cin>>pass))return 3;
        if(pass==1)cutout_block.insert(BlockType(i));
        if(pass==2)translucent_block.insert(BlockType(i));
    }
    vector<ivec2> keys;
    for(auto &file:fs::directory_iterator("map/region")){
        int x,z;
        if(sscanf(file.path().stem().string().c_str(),"%d_%d",&x,&z)==2)
            keys.push_back({x,z});
    }
    sort(keys.begin(),keys.end(),[](ivec2 l,ivec2 r){return l.z!=r.z?l.z<r.z:l.x<r.x;});
    assert(keys.size()==732);
    ChunksFaces.prepare_export();
    array<ofstream,3> streams;
    for(int i=0;i<3;i++) streams[i].open("pass"+to_string(i)+".bin",ios::binary);
    vector<uint8_t> volume(608*400*128);
    size_t total=0;
    for(auto k:keys) {
        ChunksFaces.recal_chunk(k);
        auto& faces=ChunksFaces.faces.at(k);
        for(int pass=0; pass<3; ++pass){
            auto& list=faces[pass];
            if(!list.empty())streams[pass].write((char*)list.data(),list.size()*sizeof(GPUFace));
            total+=list.size();
        }
        auto snapshot=chunks.snapshot_chunk(k);
        for(int x=0;x<16;x++)for(int z=0;z<16;z++)for(int y=0;y<128;y++){
            const auto& block=(*snapshot)[x][y][z];
            int i=((y*400+k.z*16+z+128)*608+k.x*16+x);
            volume.at(i)=uint8_t(block.type);
        }
    }
    // Exercise the same visitor collision code and spawn chunk as the app.
    stage.page=Page::world;
    player.position=world_spawn;
    for(int i=0;i<20;++i)control();
    float ground=player.y;
    assert(fabs(ground-world_spawn.y)<.1f);
    iosControls.key(0x2c,true,true);
    iosControls.key(0x2c,false,true);
    control();
    assert(player.y>ground+.08f);
    float peak=player.y;
    for(int i=1;i<60;++i){control();peak=max(peak,player.y);}
    assert(peak>ground+.92f&&fabs(player.y-ground)<.01f);
    cout<<"Space tap at spawn, peak "<<peak-ground<<", landed at "<<player.y<<"\n";
    for(int i=0;i<60;++i){iosControls.key(0x2c,true,true);control();}
    assert(fabs(player.y-ground)<.01f);
    iosControls.key(0x2c,false,true);
    stage.input.on=true;
    iosControls.key(0x2c,true,true);
    control();
    assert(player.y==ground && !iosControls.held);
    stage.input.on=false;
    stage.settings.double_jump_flight=true;
    iosControls.key(0x2c,true,true);
    control();
    iosControls.key(0x2c,false,true);
    control();
    iosControls.key(0x2c,true,true);
    control();
    assert(player.visitor_flight);
    iosControls.reset();
    assert(!iosControls.key(0x2c,true,false));
    iosControls.key(0x1a,true,true);
    iosControls.key(0x52,true,true);
    iosControls.key(0x1a,false,true);
    assert(iosControls.advance()==1);
    float z0=player.z;
    for(int i=0;i<5;++i)control();
    assert(player.advance==0&&player.z<z0);
    iosControls.reset();
    cout<<"Held space, input suppression, double jump, arrows and reset passed\n";
    FrameBudget budget;
    static_assert(FrameBudget::target==60);
    for(int i=0;i<120;i++)budget.tick(1./60.,0);
    assert(budget.level==0);
    for(int i=0;i<180;i++)budget.tick(1./30.,0);
    assert(budget.level==3);
    for(int i=0;i<1500;i++)budget.tick(1./60.,0);
    assert(budget.level==0);
    budget.tick(.016,2);
    assert(budget.level==2 && budget.scale(2556,1179)<.62f);
    cout<<"60 Hz policy, sustained 30 Hz load, recovery and thermal floor passed\n";
    FrameBudget calibrated;
    calibrated.configure(true,false);
    assert(calibrated.level==2);
    for(int i=0;i<3600;i++)calibrated.tick(1./60.,0);
    assert(calibrated.level==2);
    for(int i=0;i<120;i++)calibrated.tick(1./30.,0);
    assert(calibrated.level==3);
    // Three steps up, each needs 12 stable 36-frame windows plus cooldown.
    for(int i=0;i<3*(12*36+12)+36;i++)calibrated.tick(1./60.,0,true);
    assert(calibrated.level==0);
    calibrated.tick(1./60.,0,false);
    assert(calibrated.level==2);
    cout<<"Calibrated iPhone start, pressure and smooth edge override passed\n";
    ofstream data("volume.bin",ios::binary);
    data.write((char*)volume.data(),volume.size());
    cout<<keys.size()<<" map chunks, "<<total<<" merged faces\n";
    if(!data || !streams[0] || !streams[1] || !streams[2])return 4;
    return 0;
} catch(const std::exception& e) {
    cerr<<e.what()<<endl;
    return 1;
}
