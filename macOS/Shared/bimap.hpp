#pragma once
#include <unordered_map>
#include <stdexcept>
#include <utility>
#include <concepts>
#include <initializer_list>
#include <iterator>

template<class K,class V,class HashK=std::hash<K>,class EqK=std::equal_to<K>,class HashV=std::hash<V>,class EqV=std::equal_to<V>>
class bimap{
private:
    std::unordered_map<K,V,HashK,EqK> fwd_;
    std::unordered_map<V,K,HashV,EqV> bwd_;

public:
    bimap()=default;

    bimap(std::initializer_list<std::pair<const K,V>> il){
        for(const auto& p:il) insert_or_assign(p.first,p.second);
    }

    template<std::input_iterator InputIt>
    bimap(InputIt first,InputIt last){
        for(auto it=first; it!=last; ++it) insert_or_assign(it->first,it->second);
    }

    // 正向查找 (K -> V)
    const V* find_by_key(const K& k)const{
        auto it=fwd_.find(k);
        return it==fwd_.end()?nullptr:&it->second;
    }

    // 反向查找 (V -> K)
    const K* find_by_value(const V& v)const{
        auto it=bwd_.find(v);
        return it==bwd_.end()?nullptr:&it->second;
    }

    // 正向读取 (K -> V)
    const V& at_by_key(const K& k)const{
        auto it=fwd_.find(k);
        if(it==fwd_.end()) throw std::out_of_range("bimap: key not found");
        return it->second;
    }

    // 反向读取 (V -> K)
    const K& at_by_value(const V& v)const{
        auto it=bwd_.find(v);
        if(it==bwd_.end()) throw std::out_of_range("bimap: value not found");
        return it->second;
    }

    // 正向 [] (K -> V)，使用匿名模板参数规避 MSVC Bug
    template<class=void> requires (!std::same_as<K,V>)
        const V& operator[](const K& k)const{ return at_by_key(k); }

    // 反向 [] (V -> K)，增加一个哑元模板参数，使其模板签名与正向不同
    template<class=void,class=void> requires (!std::same_as<K,V>)
        const K& operator[](const V& v)const{ return at_by_value(v); }

    // 当 K 与 V 类型相同时，明确禁用 []
    template<class=void> requires (std::same_as<K,V>)
        void operator[](const K&)const=delete;

    // 正向 contains (K -> V)
    template<class=void> requires (!std::same_as<K,V>)
        bool contains(const K& k)const{ return fwd_.contains(k); }

    // 反向 contains (V -> K)，增加哑元模板参数
    template<class=void,class=void> requires (!std::same_as<K,V>)
        bool contains(const V& v)const{ return bwd_.contains(v); }

    // 当 K 与 V 类型相同时，明确禁用 contains
    template<class=void> requires (std::same_as<K,V>)
        bool contains(const K&)const=delete;

    // 写入操作
    void insert_or_assign(const K& k,const V& v){
        auto fit=fwd_.find(k);
        if(fit!=fwd_.end()&&fit->second==v) return;

        auto bit=bwd_.find(v);
        if(bit!=bwd_.end()){
            fwd_.erase(bit->second);
            bwd_.erase(bit);
        }
        fit=fwd_.find(k);
        if(fit!=fwd_.end()){
            bwd_.erase(fit->second);
            fwd_.erase(fit);
        }
        fwd_.emplace(k,v);
        bwd_.emplace(v,k);
    }

    bool try_insert(const K& k,const V& v){
        if(fwd_.contains(k)||bwd_.contains(v)) return false;
        fwd_.emplace(k,v);
        bwd_.emplace(v,k);
        return true;
    }

    bool contains_key(const K& k)const{ return fwd_.contains(k); }
    bool contains_value(const V& v)const{ return bwd_.contains(v); }

    void erase_key(const K& k){
        if(auto it=fwd_.find(k); it!=fwd_.end()){
            bwd_.erase(it->second);
            fwd_.erase(it);
        }
    }
};