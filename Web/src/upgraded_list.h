#pragma once//防止头文件被重复包含
#include<unordered_map>
#include<vector>
#include<stdexcept>

template<typename T>
class upgraded_list{
private:
	struct Node{
		T value;
		int prev;
		int next;
		bool valid;

		Node():prev(-1),next(-1),valid(false){}
		Node(const T& val,int p,int n):value(val),prev(p),next(n),valid(true){}
	};

	std::vector<Node>nodes;
	std::unordered_map<T,int>value_to_index;
	int head;
	int tail;
	int free_head;
	size_t count;

	int allocate_node(){
		if(free_head!=-1){
			int index=free_head;
			free_head=nodes[index].next;
			return index;
		}
		nodes.emplace_back();
		return nodes.size()-1;
	}

	void deallocate_node(int index){
		nodes[index].next=free_head;
		nodes[index].prev=-1;
		nodes[index].valid=false;
		free_head=index;
	}

public:
	upgraded_list():head(-1),tail(-1),free_head(-1),count(0){}

	//O(1)随机删除元素
	void erase(const T& value){
		auto it=value_to_index.find(value);
		if(it==value_to_index.end()){
			return;//元素不存在
		}

		int index=it->second;
		int prev_index=nodes[index].prev;
		int next_index=nodes[index].next;

		//更新前后节点的指针
		if(prev_index!=-1)nodes[prev_index].next=next_index;
		else head=next_index;

		if(next_index!=-1)nodes[next_index].prev=prev_index;
		else tail=prev_index;

		deallocate_node(index);
		value_to_index.erase(it);
		--count;
	}

	//O(1)添加元素到末尾
	void push_back(const T& value){
		erase(value);

		int new_index=allocate_node();
		nodes[new_index]=Node(value,tail,-1);
		value_to_index[value]=new_index;

		if(tail!=-1)nodes[tail].next=new_index;
		else head=new_index;

		tail=new_index;
		++count;
	}

	//O(1)获取元素数量
	size_t size()const{
		return count;
	}

	//O(1)获取第一个元素
	T front()const{
		if(head==-1){
			throw std::runtime_error("Set is empty");
		}
		return nodes[head].value;
	}

	//检查是否为空
	bool empty()const{
		return count==0;
	}

	//检查元素是否存在
	bool contains(const T& value)const{
		return value_to_index.find(value)!=value_to_index.end();
	}

	~upgraded_list()=default;//显式指定：当对象超出作用域或被显式删除时，自动调用析构函数来执行清理工作

	//禁止拷贝构造和赋值
	upgraded_list(const upgraded_list&)=delete;
	upgraded_list& operator=(const upgraded_list&)=delete;
};