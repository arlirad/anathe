#include "config.hpp"
#include "dhcp/leaser.hpp"
#include "dhcp/option.hpp"
#include "dhcp/packet.hpp"

#include <cstdio>
#include <cstring>
#include <fstream>
#include <string>
#include <unistd.h>

static int failures = 0;

#define CHECK(condition)                                                         \
    do {                                                                         \
        if (!(condition)) {                                                      \
            fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, #condition); \
            failures++;                                                          \
        }                                                                        \
    } while (0)

static std::string temp_path(const char* suffix) {
    return "/tmp/anathe-test-" + std::to_string(getpid()) + "-" + suffix;
}

static void test_endian() {
    big_endian<uint32_t> value;
    value = 0x12345678u;
    CHECK(static_cast<uint32_t>(value) == 0x12345678u);
}

static void test_config() {
    std::string path = temp_path("dhcp.cfg");

    {
        std::ofstream file(path);
        file << "router 192.168.1.1\n"
             << "mask 255.255.255.0\n"
             << "next 192.168.1.254\n"
             << "dnssuffix lan\n"
             << "dnsserver 1.1.1.1\n"
             << "dnsserver 1.0.0.1\n"
             << "dynamicstart 192.168.1.100\n"
             << "dynamicend 192.168.1.200\n"
             << "leasetime 7200\n"
             << "ntpserver 192.168.1.2\n"
             << "boothostname boot\n"
             << "bootfilename pxelinux.0\n";
    }

    Config config;
    config.read(path.c_str());

    CHECK(static_cast<uint32_t>(config.router_addr) == 0xC0A80101u);
    CHECK(static_cast<uint32_t>(config.mask) == 0xFFFFFF00u);
    CHECK(static_cast<uint32_t>(config.next_addr) == 0xC0A801FEu);
    CHECK(config.dns_suffix == "lan");
    CHECK(config.dns_servers.size() == 2);
    CHECK(static_cast<uint32_t>(config.dns_servers[0]) == 0x01010101u);
    CHECK(static_cast<uint32_t>(config.dns_servers[1]) == 0x01000001u);
    CHECK(static_cast<uint32_t>(config.dynamic_start) == 0xC0A80164u);
    CHECK(static_cast<uint32_t>(config.dynamic_end) == 0xC0A801C8u);
    CHECK(config.lease_time == 7200u);
    CHECK(config.ntp_servers.size() == 1);
    CHECK(static_cast<uint32_t>(config.ntp_servers[0]) == 0xC0A80102u);
    CHECK(config.boot_hostname == "boot");
    CHECK(config.boot_filename == "pxelinux.0");

    remove(path.c_str());
}

static void test_options() {
    uint8_t           data[32] = {};
    dhcp_optionwriter writer(data);
    uint8_t           offer = DHCP_OFFER;
    writer.write<uint8_t>(53, offer);
    ipv4_addr mask(255, 255, 255, 0);
    writer.write(1, mask);
    writer.write(255);
    CHECK(writer.length() == 10);

    dhcp_optionreader reader(data, writer.length());
    auto              first = reader.read();
    CHECK(first.has_value());
    CHECK(first->type == 53);
    CHECK(first->len == 1);
    CHECK(first->data[0] == DHCP_OFFER);

    auto second = reader.read();
    CHECK(second.has_value());
    CHECK(second->type == 1);
    CHECK(second->len == 4);
    CHECK(second->data[0] == 255);
    CHECK(second->data[1] == 255);
    CHECK(second->data[2] == 255);
    CHECK(second->data[3] == 0);
    CHECK(!reader.read().has_value());

    uint8_t           padded[] = {0, 1, 1, 5};
    dhcp_optionreader padded_reader(padded, sizeof(padded));
    auto              padded_option = padded_reader.read();
    CHECK(padded_option.has_value());
    CHECK(padded_option->type == 1);
    CHECK(padded_option->len == 1);
    CHECK(padded_option->data[0] == 5);

    uint8_t           truncated[] = {53, 4, 1};
    dhcp_optionreader truncated_reader(truncated, sizeof(truncated));
    CHECK(!truncated_reader.read().has_value());
}

static void test_leaser() {
    std::string statics = temp_path("static.cfg");
    std::string leases  = temp_path("leases");
    remove(leases.c_str());

    {
        std::ofstream file(statics);
        file << "aa:bb:cc:dd:ee:ff 192.168.0.20\n";
    }

    DHCPLeaser leaser(statics.c_str(), leases.c_str());

    mac_addr  static_mac(0xaa, 0xbb, 0xcc, 0xdd, 0xee, 0xff);
    mac_addr  mac(0x02, 0x00, 0x00, 0x00, 0x00, 0x01);
    mac_addr  empty_mac(0, 0, 0, 0, 0, 0);
    ipv4_addr static_addr(192, 168, 0, 20);
    ipv4_addr leased(192, 168, 0, 100);
    ipv4_addr start(192, 168, 0, 100);
    ipv4_addr end(192, 168, 0, 110);

    CHECK(leaser.get(static_mac) == static_addr);
    CHECK(leaser.get(mac) == ipv4_addr(0, 0, 0, 0));
    CHECK(leaser.get_new(start, end) == start);

    leaser.lease(mac, leased, 60);
    CHECK(leaser.get(mac) == leased);
    CHECK(leaser.get_new(start, end) == ipv4_addr(192, 168, 0, 101));

    leaser.release(mac, ipv4_addr(192, 168, 0, 101));
    CHECK(leaser.get(mac) == leased);

    leaser.release(mac, leased);
    CHECK(leaser.get(mac) == ipv4_addr(0, 0, 0, 0));
    CHECK(leaser.ownerof(leased) == empty_mac);
    CHECK(leaser.get_new(start, end) == start);

    remove(statics.c_str());
    remove(leases.c_str());
}

int main() {
    test_endian();
    test_config();
    test_options();
    test_leaser();

    if (failures != 0) {
        fprintf(stderr, "anathe tests: %d failure(s)\n", failures);
        return 1;
    }

    printf("anathe tests: all passed\n");
    return 0;
}
