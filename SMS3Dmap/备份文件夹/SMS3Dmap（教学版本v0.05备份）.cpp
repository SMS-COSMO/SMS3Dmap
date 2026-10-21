
#include"随机字符串.h"
#include<iostream>
#include<cstdlib>//C风格随机数
#include"renderAPI.h"
#include"esUtil.h"
//#include"test.h"

using namespace std;


extern"C"{
	int esMain(ESContext* esContext);//主入口函数声明，使用C语言链接规范
}

//

// 包装回调
void Init(ESContext* esContext){
	try{
		F3r.Init();
		tr.init_text_rendering();
		l2r.init();
		l3r.init();
		p2r.init();

		glEnable(GL_DEPTH_TEST); //启用深度测试，确保正确的遮挡关系
		glEnable(GL_CULL_FACE);//启用面剔除，提升性能（不渲染背面）
		// 启用混合以正确呈现带透明通道的文字纹理
		glEnable(GL_BLEND);
		glBlendFunc(GL_SRC_ALPHA,GL_ONE_MINUS_SRC_ALPHA);
	}
	catch(const exception& e) {
		cerr<<"初始化发生异常: "<<e.what()<<endl;
		while(1){}
	}
}
void Draw(ESContext* esContext){
	try{
		control();//处理输入控制玩家移动
		set_block();//处理输入设置方块

		glEnable(GL_DEPTH_TEST);
		F3r.Draw();
		auto set_pos=point_block(player.position,player.direction,1,0);
		if(set_pos){
			ivec3 pos=*set_pos;
			draw(Primitive::lines_3D,{pos,pos+ivec3{1,0,0},pos+ivec3{1,0,1},pos+ivec3{0,0,1},pos},{1,0,0,-1});
			draw(Primitive::lines_3D,{pos+ivec3{0,1,0},pos+ivec3{1,1,0},pos+ivec3{1,1,1},pos+ivec3{0,1,1},pos+ivec3{0,1,0}},{1,0,0,-1});
			draw(Primitive::lines_3D,{pos,pos+ivec3{0,0,1},pos+ivec3{0,1,1},pos+ivec3{0,1,0},pos},{1,0,0,-1});
			draw(Primitive::lines_3D,{pos+ivec3{1,0,0},pos+ivec3{1,0,1},pos+ivec3{1,1,1},pos+ivec3{1,1,0},pos+ivec3{1,0,0}},{1,0,0,-1});
		}

		glDisable(GL_DEPTH_TEST);
		//draw(Primitive::text_2D,{0,0},"abc",300,vec4{1.0, 0, 0, 0.5});//tr.debug();
		int FPS_height=30;
		int FPS_width=get_2Dtext_width("FPS帧率：",FPS_height);//tr.debug();
		draw(Primitive::text_2D,{-window_width/2+FPS_height/2+FPS_width/2,-window_height/2+FPS_height},"FPS帧率：",FPS_height,vec4{0.0,0.0,1.0,1.0});//显示FPS标签
		string FPS=to_string(getFPS());
		draw(Primitive::text_2D,{-window_width/2+FPS_height/2+FPS_width+get_2Dtext_width(FPS,FPS_height)/2,-window_height/2+FPS_height},FPS,FPS_height,vec4{0.0,0.0,1.0,1.0});//显示FPS

		//绘制准心
		draw(Primitive::lines_2D,{pair{-10,0},pair{10,0}},{1,1,1,-1});
		draw(Primitive::lines_2D,{pair{0,-10},pair{0,10}},{1,1,1,-1});

		//draw(Primitive::polygon_2D,{pair{-10,-10},pair{0,12},pair{20,0},pair{10,10},pair{-10,10}},{1,0,0,1});
	}
	catch(const exception& e) {
		cerr<<"绘制发生异常: "<<e.what()<<endl;
		while(1){}
	}
}
void Shutdown(ESContext* esContext){ F3r.Shutdown(); }
/*int main() {
	thread auto_save(&chunks_struct::auto_save,&chunks); auto_save.detach();
	thread try_save(&chunks_struct::try_save,&chunks); try_save.detach();
	id_int[""]=id_int.size(); int_id[int_id.size()]="";
	id_int["标准方块"]=id_int.size(); int_id[int_id.size()]="标准方块";
	for(int i=1; i<=100; i++) {
		string x=rs();
		id_int[x]=id_int.size(); int_id[int_id.size()]=x;
	}
	for(int x=0; x<=15; x++)
		for(int y=-20; y<=107; y++)
			for(int z=0; z<=15; z++)
				if(int_id[chunks(x,y,z).first]=="标准方块") {//
					printf("%d %d %d\n",x,y,z);//
					//printf("%d %d %d",x,y,z);
					//cout<<int_id[chunks(x,y,z).first]<<endl;
				}
	for(int x=0; x<=15; x++)
		for(int y=-20; y<=107; y++)
			for(int z=0; z<=15; z++) {
				chunks.write(x,y,z,pair<int16_t,uint8_t>(rand()%100,0));
			}

	chunks.write(0,0,0,make_pair(1,0));
	//chunks.write(0,0,1,make_pair(1,0));
	chunks.write(0,0,2,make_pair(1,0));
	chunks.write(0,0,3,make_pair(1,0));
	//chunks.write(0,0,4,make_pair(1,0));
	chunks.write(0,0,14,make_pair(1,0));
	chunks.write(0,0,15,make_pair(1,0));
	chunks.save();
	//chunks.write(0,0,16,make_pair(1,0));
	//chunks(-1,-1,-1);

	while(1) {}
	double s=0;
	for(int n=1; n<=10; n++) {
		auto start=chrono::high_resolution_clock::now();
		//chunks.save();
		auto end=chrono::high_resolution_clock::now();
		s+=chrono::duration<double,milli>(end-start).count();
		if(n%10==0)cout<<"执行时间:"<<s/n<<"毫秒"<<endl;
	}

}*/

// 主入口函数：框架初始化流程
int esMain(ESContext* esContext)
{
	try{



	player.position=vec3(0,-20,5);
	chunks.write(0,-20,0,{BlockType::cube,0});
	chunks.write(0,-20,1,{BlockType::cube,0});
	/*srand(time(nullptr));
	for(int x=-2;x<=2;x++)for(int z=-2;z<=2;z++){
	for(int i=0;i<=15;i++)
		for(int j=-Ydelta;j<=107;j++)
			for(int k=0;k<=15;k++)
				if(rand()%20==0)
				chunks.write(i+16*x,j,k+16*z,{BlockType::cube,0},0);
	ChunksFaces.calculate_faces({x,z});
	}*/
	/**/for(int i=0;i<=15;i++)
		for(int j=-Ydelta;j<=107;j++)
			for(int k=0;k<=15;k++)
				if(rand()%10==0)
					chunks.write(i,j,k,{BlockType::brick,0},0);
	ChunksFaces.calculate_faces({0,0});

	if(esContext==NULL) return GL_FALSE;
	esCreateWindow(esContext,"SMS3Dmap",window_width,window_height,ES_WINDOW_RGB|ES_WINDOW_DEPTH);// 创建窗口
	Init(esContext);
	esRegisterShutdownFunc(esContext,Shutdown); // 注册关闭时的清理回调
	esRegisterDrawFunc(esContext,Draw);        // 注册每帧绘制回调
	return GL_TRUE;
	}
	catch(const exception& e) {
		cerr<<"发生异常: "<<e.what()<<endl;
		while(1){}
		return GL_FALSE;
	}
}
