#include "inbox.hpp"
#include <iostream>
int main(){
  Inbox in(19891,std::string(32,'a'));
  in.ready();
  std::cout<<"ready"<<std::endl;
  for(int i=0;i<10;++i){
    auto b=in.next();
    if(!b.empty())return b[0].at("update_id")==123 && in.next().empty()?0:1;
  }
  return 2;
}
