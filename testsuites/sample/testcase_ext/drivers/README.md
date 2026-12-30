# RK3568 concession-driver test suite (slave-side)

Hardware test cases for the concession drivers on the slave core (LiteOS-M on CPU3): CAN, GE NIC, UART and TIMER.
Self-contained: in-controller loopback or an on-board network, no external bus, no dependency on the mica service framework.

## 1. Build

### 1.1 Prerequisites

- Code tree: the OpenHarmony evolve repo project (`kernel/liteos_m` is the kernel repo)
- Product: `rk3568_m_testsuits` (vendor/hihope/rk3568_m_testsuits)
- Board dependencies: `LOSCFG_MCS=y` and the driver macros (`LOSCFG_MCS_CAN` / `LOSCFG_MCS_NET` / `LOSCFG_MCS_TIMER` / `LOSCFG_RK3568_UART`), all in the product config

### 1.2 Kconfig entry

```
config TEST_MCS_DRV_SUITE
    bool "testsuites/sample/drivers (concession-driver cases)"
    default n
    depends on PLATFORM_RK3568_M
    depends on MCS
```

Enable it in the product's `vendor/hihope/rk3568_m_testsuits/kernel_configs/debug.config` (default n, so nothing is built into a clean product):

```
LOSCFG_TEST_MCS_DRV_SUITE=y
```

### 1.3 Firmware forms

| Form | debug.config | Behaviour |
|---|---|---|
| drivers only | `TEST_MCS_DRV_SUITE=y`, all three `TEST_ICUNIT_*` not set | only the driver batch runs at boot (~300 KB firmware) |
| form A (kernel + drivers) | `KERNEL_TEST=y` (TEST_ICUNIT_KERNEL defaults to y) + `TEST_MCS_DRV_SUITE=y` | the driver batch runs before the kernel batch (ItDriverSuite is called before TestKernel) |
| clean product | TEST_MCS_DRV_SUITE not set (default n) | no cases are built in |

### 1.4 Build command

```bash
cd <evolve >
./build.sh --product-name rk3568_m_testsuits
```

## 2. Run

The driver batch runs automatically when the slave core starts: the master core pulls up the slave core, which enters
ItDriverSuite and runs the domains in order (can, net, uart, timer), reporting Passed/Failed over the serial port until
`--- Test End ---`.

### 2.1 Manual run (hdc)

```bash
hdc tconn <IP>:8710
hdc file send out/rk3568_m/rk3568_m_testsuits/OHOS_Image /data/liteos-m.elf
hdc file send <master-code>/device/soc/rockchip/rk3568/mcs/mcs_km/mcs_km.ko /data/
hdc file send <master-code>/device/board/hihope/rk3568_amp/net/mcs_net.ko /data/
hdc file send <master-code>/device/board/hihope/rk3568_amp/can/mcs_can.ko /data/

hdc shell "insmod /data/mcs_km.ko && insmod /data/mcs_net.ko && insmod /data/mcs_can.ko"
hdc shell "chmod +x /data/host_server; export LD_LIBRARY_PATH=/data/lib; \
           nohup /data/host_server -f /data/liteos-m.elf -boot > /data/host_srv.log 2>&1 &"

hdc shell "cat /data/host_srv.log"
```

```bash
<skills>/board-test-runner/scripts/rk3568/run.sh
<skills>/board-test-runner/scripts/rk3568/proxy/run.sh
```

### 2.2 Serial markers

| Marker | Meaning |
|---|---|
| `[drv-suite] enter drivers batch` | the driver batch starts |
| `[Passed]-ItDriverCan201-...` | one case passed (the case name is its number) |
| `--- Test End ---` | the batch finished normally (the result is trustworthy) |
| `Exception Information` | the slave core crashed (the run stops after the summary) |

### 2.3 Domain dependencies

| Domain | Dependency |
|---|---|
| can | none (in-controller loopback) |
| net | none required (receive cases prefer background broadcast traffic on the subnet; Net210 needs the peer to ping the GMAC1 subnet) |
| uart | none (MCR internal loopback) |
| timer | none |

## 3. Known issues

| Case | Status |
|---|---|
| ItDriverCan208 | known -11 EAGAIN issue (reported, pending) |
| ItDriverNet210 | GE PHY negotiation timing fails with high probability (intermittent) |
| ItDriverCan/Net 301+ | stress family (sensitive to the environment) |
| ItDriverUart001-003/201-204/301-302 | assertion failures (under debugging) |
| ItDriverTimer204 | intermittent failure, RetCode 0x4 |
