#include "config.hpp"
#include "dhcp/leaser.hpp"
#include "dhcp/server.hpp"

#include <cstdio>
#include <cstdlib>
#include <cstring>

Config config;

DHCPServer server = DHCPServer();

struct Options {
    const char* config_path  = "dhcp.cfg";
    const char* statics_path = "static.cfg";
    const char* leases_path  = "leases";
};

void usage(const char* program) {
    fprintf(stderr, "usage: %s [--config FILE] [--statics FILE] [--leases FILE]\n", program);
}

bool parse_options(int argc, char** argv, Options& options) {
    auto take_value = [&](int& index, const char*& value) {
        if (index + 1 >= argc) {
            fprintf(stderr, "%s: missing value for %s\n", argv[0], argv[index]);
            return false;
        }
        value = argv[++index];
        return true;
    };

    for (int i = 1; i < argc; i++) {
        const char* arg = argv[i];

        if (strcmp(arg, "--config") == 0) {
            if (!take_value(i, options.config_path))
                return false;
        }
        else if (strcmp(arg, "--statics") == 0) {
            if (!take_value(i, options.statics_path))
                return false;
        }
        else if (strcmp(arg, "--leases") == 0) {
            if (!take_value(i, options.leases_path))
                return false;
        }
        else if (strcmp(arg, "--help") == 0 || strcmp(arg, "-h") == 0) {
            usage(argv[0]);
            exit(EXIT_SUCCESS);
        }
        else {
            fprintf(stderr, "%s: unknown option: %s\n", argv[0], arg);
            return false;
        }
    }

    return true;
}

void handle(dhcp_request& request, DHCPLeaser& leaser);

int main(int argc, char** argv) {
    Options options;
    if (!parse_options(argc, argv, options)) {
        usage(argv[0]);
        return EXIT_FAILURE;
    }

    net_init();

    if (server.start() != 0) {
        perror("server.start failed");
        exit(EXIT_FAILURE);
    }

    DHCPLeaser leaser(options.statics_path, options.leases_path);
    leaser.print_leases(stdout);
    config.read(options.config_path);

    while (true) {
        auto request_try = server.recv();
        if (!request_try.has_value())
            break;

        handle(request_try.value(), leaser);
    }

    return 0;
}

void handle(dhcp_request& request, DHCPLeaser& leaser) {
    if (!config.dns_suffix.empty()) {
        strncpy(request.domain, config.dns_suffix.c_str(), sizeof(request.domain) - 1);
        request.domain[sizeof(request.domain) - 1] = '\0';
    }

    if (!config.boot_hostname.empty()) {
        strncpy(request.boot_hostname, config.boot_hostname.c_str(),
                sizeof(request.boot_hostname) - 1);
        request.boot_hostname[sizeof(request.boot_hostname) - 1] = '\0';
    }

    if (!config.boot_filename.empty()) {
        strncpy(request.boot_filename, config.boot_filename.c_str(),
                sizeof(request.boot_filename) - 1);
        request.boot_filename[sizeof(request.boot_filename) - 1] = '\0';
    }

    if (request.release) {
        auto rl_addr = request.client_addr;
        leaser.release(request.client_hw, request.client_addr);

        printf("Released address: %i.%i.%i.%i\n", rl_addr[0], rl_addr[1], rl_addr[2], rl_addr[3]);
        return;
    }

    request.dns        = config.dns_servers;
    request.ntp        = config.ntp_servers;
    request.lease_time = config.lease_time;

    auto addr      = leaser.get(request.client_hw);
    bool is_static = addr != ipv4_addr();

    if (!is_static)
        addr = request.client_addr ? request.client_addr
                                   : leaser.get_new(config.dynamic_start, config.dynamic_end);

    printf("Giving address: %i.%i.%i.%i\n", addr[0], addr[1], addr[2], addr[3]);

    if (request.discover) {
        request.client_addr = addr;
        request.mask        = config.mask;
        request.router_addr = config.router_addr;
        request.next_addr   = config.next_addr;

        server.offer(request);
    }
    else if (request.request) {
        if (is_static) {
            if (request.client_addr != addr) {
                server.nack(request);
                return;
            }
        }
        else {
            if (addr < config.dynamic_start || addr > config.dynamic_end) {
                server.nack(request);
                return;
            }
        }

        auto owner = leaser.ownerof(request.client_addr);
        if (owner && owner != request.client_hw) {
            server.nack(request);
            return;
        }

        request.client_addr = addr;
        request.mask        = config.mask;
        request.router_addr = config.router_addr;
        request.next_addr   = config.next_addr;

        if (!is_static)
            leaser.lease(request.client_hw, request.client_addr, config.lease_time);

        server.ack(request);
    }
}
