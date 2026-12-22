#define NO_RENDER
#include"world_data.h"
//#include"test.h"
#include <fstream>
#include <iostream>
#include <string>
#include <filesystem>
#include<system_error>
using namespace std;
#define identity(type) {#type,BlockType::type},
unordered_map<string,BlockType>block_transform_map={
	identity(air)
	{"light",BlockType::air},
	{"bricks",BlockType::brick},
	identity(glass)
	{"dead_brain_coral_block",BlockType::gray_brick},
	identity(grass_block)
	{"black_stained_glass_pane",BlockType::black_glass_pane},
	{"raw_copper_block",BlockType::red_and_yellow_brick},
	{"chiseled_quartz_block",BlockType::marble},
	identity(polished_andesite)
	identity(smooth_stone_slab)
	identity(water)
	{"polished_deepslate_slab",BlockType::polished_deepslate_slab},
	{"barrel",BlockType::brown_block},
	{"yellow_shulker_box",BlockType::yellow_block},
	{"lime_shulker_box",BlockType::green_block},
	{"light_blue_shulker_box",BlockType::blue_block},
	{"white_concrete",BlockType::white_block},
	{"quartz_slab",BlockType::ceiling},
	identity(acacia_leaves)
	identity(jungle_leaves)
	identity(spruce_leaves)
	identity(acacia_log)
	identity(white_concrete_powder)
	identity(light_blue_terracotta)
	identity(calcite)
	{"red_concrete_powder",BlockType::red_block},//红色混凝土粉末
	identity(gray_concrete_powder)
	identity(green_wool)
	identity(blue_terracotta)
	identity(polished_granite)
	identity(andesite)
	identity(polished_andesite_slab)
	identity(polished_andesite_stairs)
	identity(brick_wall)
	identity(granite_stairs)
	identity(smooth_stone)
	identity(red_terracotta)
	identity(prismarine)
	identity(polished_diorite)
	identity(polished_diorite_slab)
	identity(oak_log)
	identity(oak_leaves)
	{"red_shulker_box",BlockType::red_block},//红色潜影盒
	identity(cyan_stained_glass)
    identity(scaffolding)
    identity(lime_concrete)
    identity(bookshelf)
    identity(pink_concrete)
    identity(iron_block)
    identity(quartz_pillar)
    identity(brown_carpet)
    identity(light_gray_carpet)
    identity(red_carpet)
    identity(lime_carpet)
    identity(oak_stairs)
    identity(smooth_quartz_stairs)
    identity(oak_fence)
    identity(spruce_fence)
    identity(acacia_fence)
    identity(white_carpet)
    identity(cyan_carpet)
    identity(light_gray_concrete)
    identity(light_gray_wool)
    identity(light_blue_concrete)
    identity(gray_stained_glass)
};
int main() {
	player.mode=gamemode::creative;
	try{
		ifstream file(R"(我的世界深中map方块统计.txt)");
		if(!file.is_open()) {
			cerr<<"无法打开文件"<<endl;
			return 0;
		}
		auto start_time=chrono::steady_clock::now();//添加总用时功能
		for(int x=4; x<=597; x++){
			printf("%03d/%d 进度%.1f%%\n",x,597,float(x)/597*100);
			for(int z=-121; z<=268; z++)
				for(int y=-Ydelta; y<=-Ydelta+114; y++){
					string s;
					uint8_t sv; int SV;//使用整数类型读取sv，避免uint8_t被当作字符处理
					file>>s>>SV; sv=static_cast<uint8_t>(SV);
					if(s.find("_door")!=string::npos||s.find("_trapdoor")!=string::npos)chunks.write(x,y,z,{BlockType::air,sv},0);//无视门与活板门，因为会阻挡导航路径
					else if(s.find("planks")!=string::npos)chunks.write(x,y,z,{BlockType::planks,sv},0);
					else if(block_transform_map.contains(s))chunks.write(x,y,z,{block_transform_map[s],sv},0);
					else chunks.write(x,y,z,{BlockType::unknown,sv},0);
					//if(x==304&&y==5&&z==92)cout<<to_str(chunks(x,y,z).first)<<endl;
				}
			//if((x+1)%16==0)chunks.save();
		}
		cout<<"保存世界中"<<endl;
		chunks.save();
		auto end_time=chrono::steady_clock::now();
		auto duration=chrono::duration_cast<chrono::milliseconds>(end_time-start_time).count();//毫秒级精度，输出时除以1000.0即可得到秒数
		cout<<"总用时: "<<duration/1000.0<<" 秒"<<endl;
	}
	catch(const exception& e) {
		cerr<<"发生异常: "<<e.what()<<endl;
		while(1){}
	}
}