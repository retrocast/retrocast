#include "headless-host.hpp"
#include <cstdio>
#include <stdexcept>
#include <string>

int main(int argc, char **argv) {
  if (argc != 4) return 2;
  try {
    ares::headless::LoadOptions options;
    options.romPath = argv[1];
    options.baseDirectory = std::string(argv[2]) + "/state";
    options.system = ares::headless::SystemKind::Mega32X;
    ares::headless::HeadlessHost host;
    host.load(options);
    unsigned limit = std::stoul(argv[3]);
    for (unsigned frame = 1; frame <= limit; ++frame) {
      host.stepFrames(1);
      char name[32];
      std::snprintf(name, sizeof name, "/%05u.png", frame);
      try {
        host.saveVideoFrame(std::string(argv[2]) + name);
      } catch (const std::runtime_error& error) {
        if (std::string(error.what()) != "no composed video frame is available yet") throw;
        std::fprintf(stderr, "no video frame=%u\n", frame);
      }
    }
    return 0;
  } catch (const std::exception& error) {
    std::fprintf(stderr, "%s\n", error.what());
    return 1;
  }
}
