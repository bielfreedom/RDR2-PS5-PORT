// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 theghostonline
//
// Sends the payload to the console's ELF loader and waits for its report, a little each frame.
#pragma once

#include <arpa/inet.h>
#include <netinet/in.h>
#include <poll.h>
#include <signal.h>
#include <sys/socket.h>
#include <sys/time.h>
#include <unistd.h>

#include "link.hpp"

namespace port {

#ifndef LOADER_PORT
#define LOADER_PORT 9021
#endif
constexpr unsigned short kLoaderPort = LOADER_PORT;

inline sockaddr_in local(unsigned short number) {
  sockaddr_in a = {};
  a.sin_family = AF_INET, a.sin_port = htons(number), a.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
  return a;
}

inline bool send_payload(const std::vector<unsigned char>& elf, unsigned short loader = kLoaderPort) {
  const int fd = socket(AF_INET, SOCK_STREAM, 0);
  if (fd < 0) return false;
  const timeval wait = {3, 0};
  setsockopt(fd, SOL_SOCKET, SO_SNDTIMEO, &wait, sizeof(wait));
#ifdef SO_NOSIGPIPE
  const int on = 1;  // a loader that hangs up mustn't end the app
  setsockopt(fd, SOL_SOCKET, SO_NOSIGPIPE, &on, sizeof(on));
#endif
  const sockaddr_in to = local(loader);
  bool ok = connect(fd, reinterpret_cast<const sockaddr*>(&to), sizeof(to)) == 0;
  for (size_t at = 0; ok && at < elf.size();) {
    const ssize_t n = send(fd, elf.data() + at, elf.size() - at, 0);
    ok = n > 0;
    if (ok) at += size_t(n);
  }
  close(fd);
  return ok;
}

class Asking {
 public:
  enum State { kIdle, kWaiting, kDone, kNoLoader, kNoAnswer };  // kNoAnswer: the loader took it, and that was all
  ~Asking() { end(kIdle); }

  State ask(std::vector<unsigned char> elf, unsigned short loader = kLoaderPort) {
    end(kIdle), got_.clear();
    sockaddr_in at = local(0);
    socklen_t size = sizeof(at);
    in_ = socket(AF_INET, SOCK_STREAM, 0);
    const bool ok = in_ >= 0 && bind(in_, reinterpret_cast<sockaddr*>(&at), size) == 0 && listen(in_, 1) == 0 &&
                    getsockname(in_, reinterpret_cast<sockaddr*>(&at), &size) == 0 &&
                    fill(elf, ntohs(at.sin_port), false, "", "") && send_payload(elf, loader);
    return ok ? state_ = kWaiting : end(kNoLoader);
  }

  // Once a frame; `now` in seconds. kDone: `report` is filled in.
  State step(double now, Report& report) {
    if (state_ != kWaiting) return state_;
    if (since_ < 0) since_ = now;
    if (now - since_ > 12) return end(kNoAnswer);
    if (from_ < 0 && ready(in_)) from_ = accept(in_, nullptr, nullptr);
    while (from_ >= 0 && ready(from_)) {
      char buf[16384];
      const ssize_t n = recv(from_, buf, sizeof(buf), 0);
      if (n <= 0) return end(n == 0 && read_report(got_, report) ? kDone : kNoAnswer);
      got_.append(buf, size_t(n));
      if (got_.size() > 8u << 20) return end(kNoAnswer);
    }
    return state_;
  }

 private:
  static bool ready(int fd) {
    pollfd p = {fd, POLLIN, 0};
    return poll(&p, 1, 0) > 0;
  }
  State end(State s) {
    for (int* fd : {&in_, &from_})
      if (*fd >= 0) close(*fd), *fd = -1;
    since_ = -1;
    return state_ = s;
  }

  State state_ = kIdle;
  int in_ = -1, from_ = -1;
  double since_ = -1;
  std::string got_;
};

}  // namespace port
