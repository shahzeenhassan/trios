#include <cstdio>
#include <vector>
#include <string>
#include <map>
#include <algorithm>
#include <memory>
struct A{ virtual ~A(){} virtual int f(){return 1;} }; struct B:A{ int f() override{return 2;} }; static struct G{ int v; G():v(77){} } g;
int main(){ std::vector<int> v; for(int i=0;i<1000;i++) v.push_back((i*7919)%1000); std::sort(v.begin(),v.end()); std::map<std::string,int> m; m["b"]=2; m["a"]=1; std::string s; for(auto&k:m) s+=k.first+std::to_string(k.second); std::unique_ptr<A> p(new B); bool ok=v[0]==0&&v[999]==999&&s=="a1b2"&&p->f()==2&&g.v==77; printf("C++ %s\n",ok?"ALL PASSED":"FAILED"); return !ok; }
