#pragma once
#include <memory>
#include <string>
#include <nlohmann/json.hpp>
class Inbox {
  struct State;
  std::unique_ptr<State> s;
 public:
  Inbox(int port, const std::string& secret);
  ~Inbox();
  void ready();
  nlohmann::json next();
};
