#include"identifier_check.hpp"
#include<iostream>
using namespace std;
int main(){
	string name;
	while(cin>>name){
		if(isSafeCppVariableName(name))cout<<name<<" 是安全的 C++ 变量名"<<endl;
		else cout<<name<<" 不是安全的 C++ 变量名"<<endl;
	}
}