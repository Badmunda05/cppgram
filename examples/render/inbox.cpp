#include "inbox.hpp"
#include "httplib.h"
#include <condition_variable>
#include <deque>
#include <algorithm>
using Json = nlohmann::json;
struct Inbox::State {
  httplib::Server http;
  std::mutex mutex;
  std::condition_variable cv;
  std::deque<std::string> pending;
  std::deque<long long> seen;
  std::atomic<bool> ready{false};
  std::thread server;
  ~State() { http.stop(); if(server.joinable()) server.join(); }
};
Inbox::~Inbox() = default;
Inbox::Inbox(int port, const std::string& secret):s(new State) {
  auto& h=s->http;
  h.new_task_queue=[] {return new httplib::ThreadPool(2,2,8);};
  h.set_payload_max_length(262144).set_read_timeout(5).set_write_timeout(5).set_keep_alive_max_count(2);
  h.Get("/", [setup=secret.empty()](const auto&, auto& r){ r.set_content(setup?"Set RENDER_BASE_URL":"Bot is running","text/plain"); });
  h.Get("/healthz", [this](const auto&, auto& r){r.status=s->ready?200:503;r.set_content(s->ready?"OK":"Starting","text/plain");});
  if(!secret.empty()){
    if(secret.size()<32 || secret.size()>256 || !std::all_of(secret.begin(),secret.end(),[](unsigned char c){return std::isalnum(c)||c=='_'||c=='-';}))
      throw std::runtime_error("Invalid secret");
    h.Post("/telegram",[this,secret](const httplib::Request& q,httplib::Response& r){
      auto val=q.get_header_value("X-Telegram-Bot-Api-Secret-Token");
      if(val.size()!=secret.size()){r.status=403;return;}
      unsigned diff=0;
      for(size_t i=0;i<val.size();++i)diff|=val[i]^secret[i];
      if(diff){r.status=403;return;}
      if(!s->ready){r.status=503;return;}
      auto j=Json::parse(q.body,nullptr,false);
      if(!j.is_object()||!j.contains("update_id")||!j.at("update_id").is_number_integer()||
        !(j.contains("message")||j.contains("callback_query"))){r.status=400;return;}
      auto id=j.at("update_id").get<long long>();
      std::lock_guard guard(s->mutex);
      if(std::find(s->seen.begin(),s->seen.end(),id)!=s->seen.end()){r.status=200;return;}
      if(s->pending.size()>=32){r.status=503;return;}
      s->pending.push_back(q.body);
      s->seen.push_back(id);
      if(s->seen.size()>256)s->seen.pop_front();
      s->cv.notify_one();
      r.status=200;
    });
  }
  if(port<1||port>65535||!h.bind_to_port("0.0.0.0",port))throw std::runtime_error("Cannot listen");
  s->server=std::thread([this]{s->http.listen_after_bind();});
  h.wait_until_ready();
}
void Inbox::ready(){s->ready=true;}
Json Inbox::next(){
  std::unique_lock lk(s->mutex);
  Json batch=Json::array();
  if(s->cv.wait_for(lk,std::chrono::seconds(1),[this]{return !s->pending.empty();})){
    auto body=std::move(s->pending.front());s->pending.pop_front();lk.unlock();
    batch.push_back(Json::parse(body));
  }
  return batch;
}
