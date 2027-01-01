#pragma once

#include "net.hpp"

#include <stdint.h>
#include <string>
#include <vector>

class Config {
    public:
    ipv4_addr router_addr{};
    ipv4_addr mask{};
    ipv4_addr next_addr{};

    std::vector<ipv4_addr> dns_servers;
    std::string            dns_suffix;

    std::vector<ipv4_addr> ntp_servers;

    uint32_t lease_time = 0;

    ipv4_addr dynamic_start{};
    ipv4_addr dynamic_end{};

    std::string boot_hostname;
    std::string boot_filename;

    void read(const char* path);
};
