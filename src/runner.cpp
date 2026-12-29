#include "stresslab/common.hpp"

#include <fcntl.h>
#include <signal.h>
#include <sys/wait.h>
#include <unistd.h>

#include <cerrno>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <thread>

namespace stresslab {
namespace {

std::string read_fd_file(const std::string& path) {
  std::string data;
  FILE* f = fopen(path.c_str(), "rb");
  if (!f) return data;
  char buf[8192];
  size_t n = 0;
  while ((n = fread(buf, 1, sizeof(buf), f)) > 0) data.append(buf, n);
  fclose(f);
  return data;
}

// Writes `data` to a fresh temporary file and returns its path.
std::string make_temp(const std::string& data) {
  char tmpl[] = "/tmp/stresslab-XXXXXX";
  int fd = mkstemp(tmpl);
  if (fd < 0) return "";
  size_t off = 0;
  while (off < data.size()) {
    ssize_t n = write(fd, data.data() + off, data.size() - off);
    if (n <= 0) break;
    off += static_cast<size_t>(n);
  }
  close(fd);
  return std::string(tmpl);
}

std::string make_temp_empty() { return make_temp(""); }

}  // namespace

RunResult run_program(const ProgramSpec& spec, const std::string& input, int timeout_ms) {
  RunResult res;
  if (access(spec.path.c_str(), X_OK) != 0) {
    res.spawn_failed = true;
    res.err = "cannot execute " + spec.path + ": " + std::strerror(errno);
    return res;
  }

  const std::string in_path = make_temp(input);
  const std::string out_path = make_temp_empty();
  const std::string err_path = make_temp_empty();
  if (in_path.empty() || out_path.empty() || err_path.empty()) {
    res.spawn_failed = true;
    res.err = "could not create temporary files";
    return res;
  }

  const auto start = std::chrono::steady_clock::now();
  pid_t pid = fork();
  if (pid < 0) {
    res.spawn_failed = true;
    res.err = "fork failed";
    unlink(in_path.c_str()); unlink(out_path.c_str()); unlink(err_path.c_str());
    return res;
  }

  if (pid == 0) {
    // Child: stdin/stdout/stderr point at the temp files, then exec.
    int in_fd = open(in_path.c_str(), O_RDONLY);
    int out_fd = open(out_path.c_str(), O_WRONLY | O_TRUNC);
    int err_fd = open(err_path.c_str(), O_WRONLY | O_TRUNC);
    if (in_fd < 0 || out_fd < 0 || err_fd < 0) _exit(126);
    dup2(in_fd, STDIN_FILENO);
    dup2(out_fd, STDOUT_FILENO);
    dup2(err_fd, STDERR_FILENO);
    close(in_fd); close(out_fd); close(err_fd);

    std::vector<char*> argv;
    argv.push_back(const_cast<char*>(spec.path.c_str()));
    for (const auto& a : spec.args) argv.push_back(const_cast<char*>(a.c_str()));
    argv.push_back(nullptr);
    execv(spec.path.c_str(), argv.data());
    _exit(127);
  }

  // Parent: wait with a deadline, then kill.
  int status = 0;
  bool done = false;
  const auto deadline = start + std::chrono::milliseconds(timeout_ms);
  while (true) {
    pid_t w = waitpid(pid, &status, WNOHANG);
    if (w == pid) { done = true; break; }
    if (w < 0 && errno != EINTR) break;
    if (std::chrono::steady_clock::now() >= deadline) break;
    std::this_thread::sleep_for(std::chrono::microseconds(500));
  }
  if (!done) {
    kill(pid, SIGKILL);
    waitpid(pid, &status, 0);
    res.timed_out = true;
  }

  const auto elapsed = std::chrono::duration_cast<std::chrono::milliseconds>(
                           std::chrono::steady_clock::now() - start)
                           .count();
  res.elapsed_ms = static_cast<long>(elapsed);
  res.out = read_fd_file(out_path);
  res.err = read_fd_file(err_path);
  if (WIFEXITED(status)) res.exit_code = WEXITSTATUS(status);
  else if (WIFSIGNALED(status)) res.exit_code = 128 + WTERMSIG(status);

  unlink(in_path.c_str());
  unlink(out_path.c_str());
  unlink(err_path.c_str());
  return res;
}

std::string normalize(const std::string& s) {
  std::vector<std::string> lines;
  std::string cur;
  for (char c : s) {
    if (c == '\n') { lines.push_back(cur); cur.clear(); }
    else if (c != '\r') { cur.push_back(c); }
  }
  if (!cur.empty()) lines.push_back(cur);

  for (auto& line : lines) {
    while (!line.empty() && (line.back() == ' ' || line.back() == '\t')) line.pop_back();
  }
  while (!lines.empty() && lines.back().empty()) lines.pop_back();

  std::string out;
  for (size_t i = 0; i < lines.size(); ++i) {
    if (i) out.push_back('\n');
    out += lines[i];
  }
  return out;
}

bool outputs_equal(const std::string& a, const std::string& b) {
  return normalize(a) == normalize(b);
}

std::string read_file(const std::string& path) { return read_fd_file(path); }

bool write_file(const std::string& path, const std::string& data) {
  FILE* f = fopen(path.c_str(), "wb");
  if (!f) return false;
  size_t n = data.empty() ? 0 : fwrite(data.data(), 1, data.size(), f);
  fclose(f);
  return n == data.size();
}

CaseResult check_case(const ProgramSpec& brute, const ProgramSpec& fast,
                      const std::string& input, int timeout_ms) {
  CaseResult r;
  r.input = input;
  const RunResult b = run_program(brute, input, timeout_ms);
  const RunResult f = run_program(fast, input, timeout_ms);
  r.brute_ms = b.elapsed_ms;
  r.fast_ms = f.elapsed_ms;

  if (b.timed_out) {
    r.ok = false;
    r.reason = "brute force timed out (raise --timeout-ms)";
    return r;
  }
  if (b.exit_code != 0) {
    r.ok = false;
    r.reason = "brute force crashed (exit " + std::to_string(b.exit_code) + ")";
    return r;
  }
  if (f.timed_out) {
    r.ok = false;
    r.reason = "fast solution timed out";
    return r;
  }
  if (f.exit_code != 0) {
    r.ok = false;
    r.reason = "fast solution crashed (exit " + std::to_string(f.exit_code) + ")";
    r.expected = b.out;
    r.actual = f.err;
    return r;
  }
  if (!outputs_equal(b.out, f.out)) {
    r.ok = false;
    r.reason = "answers differ";
    r.expected = normalize(b.out);
    r.actual = normalize(f.out);
  }
  return r;
}

}  // namespace stresslab
