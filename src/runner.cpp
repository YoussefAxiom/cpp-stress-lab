#include "stresslab/common.hpp"

#include <fcntl.h>
#include <signal.h>
#include <sys/resource.h>
#include <sys/stat.h>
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

// Reads at most `cap` bytes; `hit_limit` says whether the file was bigger.
std::string read_fd_file(const std::string& path, std::size_t cap, bool* hit_limit) {
  std::string data;
  FILE* f = fopen(path.c_str(), "rb");
  if (!f) return data;
  char buf[8192];
  size_t n = 0;
  while ((n = fread(buf, 1, sizeof(buf), f)) > 0) {
    if (data.size() < cap) {
      const std::size_t room = cap - data.size();
      data.append(buf, n < room ? n : room);
    }
    if (data.size() >= cap) {
      if (hit_limit) *hit_limit = true;
      break;
    }
  }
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
    // Child: bound the resources it may take before exec.
    struct rlimit address_space;
    address_space.rlim_cur = static_cast<rlim_t>(kChildAddressSpaceBytes);
    address_space.rlim_max = static_cast<rlim_t>(kChildAddressSpaceBytes);
    setrlimit(RLIMIT_AS, &address_space);

    struct rlimit cpu;
    cpu.rlim_cur = static_cast<rlim_t>((timeout_ms + 999) / 1000 + 1);
    cpu.rlim_max = cpu.rlim_cur;
    setrlimit(RLIMIT_CPU, &cpu);

    struct rlimit file_size;
    file_size.rlim_cur = static_cast<rlim_t>(kMaxCapturedOutput * 4);
    file_size.rlim_max = file_size.rlim_cur;
    setrlimit(RLIMIT_FSIZE, &file_size);

    // stdin/stdout/stderr point at the temp files, then exec.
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
  struct rusage usage;
  std::memset(&usage, 0, sizeof(usage));
  const auto deadline = start + std::chrono::milliseconds(timeout_ms);
  while (true) {
    int w = wait4(pid, &status, WNOHANG, &usage);
    if (w == pid) { done = true; break; }
    if (w < 0 && errno != EINTR) break;
    if (std::chrono::steady_clock::now() >= deadline) break;
    std::this_thread::sleep_for(std::chrono::microseconds(500));
  }
  if (!done) {
    kill(pid, SIGKILL);
    wait4(pid, &status, 0, &usage);
    res.timed_out = true;
  }

  const auto wall = std::chrono::duration_cast<std::chrono::milliseconds>(
                        std::chrono::steady_clock::now() - start)
                        .count();
  res.wall_ms = static_cast<long>(wall);
  res.cpu_ms = static_cast<long>(usage.ru_utime.tv_sec * 1000 + usage.ru_utime.tv_usec / 1000 +
                                 usage.ru_stime.tv_sec * 1000 + usage.ru_stime.tv_usec / 1000);
  bool out_capped = false, err_capped = false;
  res.out = read_fd_file(out_path, kMaxCapturedOutput, &out_capped);
  res.err = read_fd_file(err_path, kMaxCapturedOutput, &err_capped);
  res.output_limit_hit = out_capped || err_capped;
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

std::string read_file(const std::string& path) {
  bool ignored = false;
  return read_fd_file(path, 1u << 22, &ignored);
}

bool write_file(const std::string& path, const std::string& data) {
  FILE* f = fopen(path.c_str(), "wb");
  if (!f) return false;
  size_t n = data.empty() ? 0 : fwrite(data.data(), 1, data.size(), f);
  fclose(f);
  return n == data.size();
}

std::string CaseResult::fingerprint() const {
  // Reason plus a coarse shape of the answers: enough to tell "wrong answer on
  // a negative array" from "crashed", without pretending to identify the exact bug.
  std::string shape = reason;
  shape += "|expected:";
  shape += expected.empty() ? "empty" : "value";
  shape += "|actual:";
  shape += actual.empty() ? "empty" : "value";
  return shape;
}

CaseResult check_case(const ProgramSpec& brute, const ProgramSpec& fast,
                      const std::string& input, int timeout_ms) {
  CaseResult r;
  r.input = input;
  const RunResult b = run_program(brute, input, timeout_ms);
  const RunResult f = run_program(fast, input, timeout_ms);
  r.brute_ms = b.wall_ms;
  r.fast_ms = f.wall_ms;
  r.brute_cpu_ms = b.cpu_ms;
  r.fast_cpu_ms = f.cpu_ms;

  if (b.spawn_failed) {
    r.ok = false;
    r.environment_error = true;
    r.reason = "could not run brute force: " + b.err;
    return r;
  }
  if (f.spawn_failed) {
    r.ok = false;
    r.environment_error = true;
    r.reason = "could not run the solution under test: " + f.err;
    return r;
  }
  if (b.output_limit_hit) {
    r.ok = false;
    r.reason = "brute force wrote more than the output cap";
    return r;
  }
  if (f.output_limit_hit) {
    r.ok = false;
    r.reason = "fast solution wrote more than the output cap";
    return r;
  }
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
