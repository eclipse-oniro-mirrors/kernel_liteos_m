# RK3568 MCS test suite (master/slave core, host-scheduled)

## 1. Build

### 1.1 Slave-core firmware (evolve project)

Apply the local patches first (companion changes outside the upstream repo boundary):

```bash
for p in kernel/liteos_m/testsuites/sample/mcs/patches/000[1-3]*.patch; do
    patch -p1 < "$p"
done
```

Product config:

```
LOSCFG_KERNEL_TEST=y
LOSCFG_TEST_MCS_SUITE=y
```

Build:

```bash
cd <evolve >
./build.sh --product-name rk3568_m_testsuits
```

Kconfig entry (default n):

```
config TEST_MCS_SUITE
    bool "testsuites/sample/mcs (mcs framework cases, host-scheduled)"
    default n
    depends on PLATFORM_RK3568_M
    depends on MCS
```

### 1.2 Host-side tools (host/)

```bash
cd kernel/liteos_m/testsuites/sample/mcs/host
./build_host.sh
```

### 1.3 Deployment set

| File | Path on the board |
|---|---|
| OHOS_Image (slave-core firmware) | /data/liteos-m.elf |
| host_server / mcs_cmd | /data/ (chmod +x) |
| mcs_km.ko / mcs_net.ko / mcs_can.ko | /data/ |
| libmica.so / libmetal.so.1 / libopen_amp.so.1 / libc.so / the dynamic loader (from the sysroot; exact names in `LDFLAGS` of `build_host.sh`) | /data/lib/ (the loader path is baked into the ELF, so the directory cannot be renamed) |

## 2. Run

```bash
hdc tconn <IP>:8710
hdc shell "insmod /data/mcs_km.ko && insmod /data/mcs_net.ko && insmod /data/mcs_can.ko"

hdc shell "export LD_LIBRARY_PATH=/data/lib; \
           nohup /data/host_server -f /data/liteos-m.elf > /data/host_srv.log 2>&1 &"

hdc shell "/data/mcs_cmd status"                 # state=IDLE/RUNNING
hdc shell "/data/mcs_cmd run rpc 1"
hdc shell "/data/mcs_cmd run rpc all"
hdc shell "/data/mcs_cmd run all"
hdc shell "/data/mcs_cmd stop"

hdc shell "cat /data/host_srv.log"
```

```bash
<skills>/board-test-runner/scripts/rk3568/run.sh sched all
<skills>/board-test-runner/scripts/rk3568/run.sh sched rpc
<skills>/board-test-runner/scripts/rk3568/run.sh sched rpc 5
```

### 2.1 Case dependencies

| Cases | Dependency |
|---|---|
| it_mcs_np_003/005/007/208/209/301, combo 403/410/414 | an external echo host reachable on the subnet (UDP:9000 and TCP:9001; deploy with `peer_agent.sh installecho`) |
| it_mcs_np_202 (in-board loopback) | none (host_passive serves 127.0.0.1:7000/7001) |
| the rest (rpc/tty/umt/pfs/system) | no external dependency |

### 2.2 Scheduling protocol

```
mcs/
├── it_mcs.h
├── mcs_test_proto.h
├── mcs_test_service.c
├── mica/{rpc,tty,umt}/
├── service/{np,pfs,system}/
├── combo/
└── host/
```

```
struct mcs_test_msg { magic, ver, cmd, seq, status, total, failed, module[12], index }
```

| cmd | Direction | Meaning |
|---|---|---|
| PING(1) | host to slave | liveness probe (reply status=0) |
| RUN_CASE(2) | host to slave | module + index (1-based): run one case |
| RUN_MODULE(3) | host to slave | module: run the whole module |
| RUN_ALL(4) | host to slave | all registered modules |
| STOP(5) | host to slave | stop after the current case (cooperative) |
| STAT(6) | host to slave | query the state (IDLE/RUNNING) |
| RSP=0x80 | - | reply flag (OR-ed into cmd) |
