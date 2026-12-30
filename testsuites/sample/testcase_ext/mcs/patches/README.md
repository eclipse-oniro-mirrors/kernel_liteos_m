# Local companion patches (apply by hand before testing mcs; not upstreamed)

| patch | Location | Purpose | Nature |
|---|---|---|---|
| 0001-libmica-test-service-hook.patch | compat/mcs/mica (mica.h, service.h, mica_service.c) | mounts the MICA_SERVICE_TEST service enum and exposes mica_get_rpdev (needed by the rpmsg-mcs-test endpoint) | test hook |
| 0002-libmica-tty-rx-buffer-leak.patch | compat/mcs/mica/tty_service.c | the held tty rx buffer is never released and exhausts the master TX pool | fix (to be reported upstream) |
| 0003-compat-pthread-stack-16k.patch | compat/mcs/compat/pthread.h | the 8 KB mica thread stack overflows under stress: 16 KB default wired through attr | fix (to be reported upstream) |
