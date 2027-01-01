# Anathe
A dumb little DHCP server that I made because I got really pissed off at my router for not letting me change the DNS addresses.


# Building

```bash
make all
```

The host executable is written to `bin/linux/anathe`.


# Running

Anathe reads three files, defaulting to paths relative to the current
directory:

```bash
./bin/linux/anathe --config dhcp.cfg --statics static.cfg --leases leases
```

`--config`, `--statics` and `--leases` override the `dhcp.cfg`, `static.cfg`
and `leases` defaults. `--help` prints the usage line.


# Tests

```bash
make test
```


# Astia cross-build

Against a sysroot assembled from `astia-packages` (libc and gcc/libstdc++),
build the native shared-library-linked executable with:

```bash
ASTIA_SYSROOT=/path/to/astia-sysroot ASTIA_ARCH=x86_64 sh packaging/astia/build.sh
```

The result is `build/astia/anathe`; the same script supports `aarch64`,
`armv7`, `i686` and `riscv64` when the corresponding sysroot and cross linker
are installed.


# License

MIT
