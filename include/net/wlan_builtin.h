/*
 * Built-in WLAN driver activation shim.
 *
 * G0245D: qcacld-2.0 is compiled into the kernel (CONFIG_QCA_CLD_WLAN=y),
 * but the Android framework still loads WiFi through libhardware_legacy's
 * insmod("/system/lib/modules/wlan.ko") / rmmod("wlan") calls.  The module
 * loader (kernel/module.c) routes those requests to the built-in driver's
 * own load/unload entry points (hdd kickstart_driver), which replicate the
 * stock module lifecycle without ever loading a binary .ko.
 */
#ifndef _NET_WLAN_BUILTIN_H
#define _NET_WLAN_BUILTIN_H

#if defined(CONFIG_QCA_CLD_WLAN) && !defined(CONFIG_QCA_CLD_WLAN_MODULE)
int wlan_builtin_load(void);
int wlan_builtin_unload(void);
int wlan_builtin_is_loaded(void);
#else
static inline int wlan_builtin_load(void)  { return -ENODEV; }
static inline int wlan_builtin_unload(void) { return -ENODEV; }
static inline int wlan_builtin_is_loaded(void) { return 0; }
#endif

#endif /* _NET_WLAN_BUILTIN_H */
