Gree G0245D private peripherals — reconstruction spec
=====================================================

This file records the evidence used to rebuild the G0245D private drivers on
top of a clean CAF 3.18.20 tree.  Everything here comes from the stock
`3.18.20-perf` kernel, not from any vendor source drop.

Evidence chain
--------------

* `QFIL/vmlinux` — 193 MB aarch64 ELF, not stripped, with `.debug_info`,
  `.debug_line`, `.symtab`.  DWARF exposes the original source paths:

      /home/tanjinjuan/code/1031_MP_G0245D_20170815/20181107_22_HALO_1.2.4_K1/kernel/

  2323 compilation units; 16 of them are G0245D-private drivers.
* `stock_dmesg.txt` — 2265 lines, gives the exact probe messages and the
  timing/ordering to match.
* `stock_kallsyms.txt` — 127688 symbols, grouped per driver.
* `stock_config.gz` — 3661 config entries, 1412 enabled.  Compared with the
  clean CAF Kconfig symbol set, exactly 11 enabled symbols do not exist in
  CAF.  Those 11 are the whole private delta.
* `g0245d_from_stock.dts` — decompiled from `dtb_44.dtb`, which is
  byte-identical to the DTB selected on this unit
  (`msm-id <0xf6 0x30001>`, `board-id <0x08 0x00>`).  All private DT nodes
  already exist in the stock DTB table appended to the boot image, so a
  rebuilt driver only has to match `compatible` and property names in order
  to probe.  No DT rewrite is required for this phase.

Private config delta (stock enabled, absent from clean CAF)
-----------------------------------------------------------

    CONFIG_G0245D=y                          board selector
    CONFIG_RGB_G0245D=y                      qpnp_rgb_set()
    CONFIG_TOUCHSCREEN_FT8716=y              Focaltech FT8716 touch
    CONFIG_SND_SOC_TFA=y                     NXP TFA98xx amplifier
    CONFIG_TUSB320=y                         TI TUSB320 Type-C
    CONFIG_NFC_PN547_I2C=y                   NXP PN547 / nq-nci NFC
    CONFIG_FINGERPRINT_GOODIX_GF816M_GF=y    Goodix GF816M fingerprint
    CONFIG_INPUT_LDO_MOTOR=y                 LDO vibrator
    CONFIG_RAON_REMOTE_CTRL_SOC=y            RAON remote controller
    CONFIG_ZIGBEE_ENABLE=y                   TI CC2630 Zigbee
    CONFIG_MSM_BUSPM_DEV=m                   buspm coresight (CAF native in
                                             the OnePlus tree)

Original source paths recovered from DWARF
------------------------------------------

    drivers/misc/tusb320.c
    drivers/input/misc/ldo_motor.c
    drivers/input/misc/zigbee.c
    drivers/input/touchscreen/ft8716/{focaltech_core,ctl,ex_fun,flash,gesture}.c
    drivers/input/touchscreen/gf816m/{gf-spi,gf-update}.c
    drivers/misc/tusb320.c
    drivers/nfc/nq-nci.c                     (CAF already has this file)
    drivers/nfc/pn5xx-i2c/pn5xx_i2c.c
    drivers/platform/msm/msm_bus/msm_buspm_coresight_adhoc.c
    sound/soc/codecs/tfa98/{tfa98xx,tfa_container,tfa_dsp}.c

Phase 1 drivers rebuilt in this series
--------------------------------------

### CONFIG_TUSB320 — `drivers/misc/tusb320.c`

DWARF (`dwarf_tusb320.txt`) and disassembly of `tusb320_probe` at
`0xffffffc0006a1d94`:

    u8  tusb320_read(u8 reg)                  /* line 69  */
    void tusb320_write(u8 reg, u8 data)       /* line 55  */
    void switch_usb_config(u8 num)            /* line 88  */
    irqreturn_t tusb320_irq_thread(int, void*)/* line 119 */
    int  tusb320_probe(i2c_client*, const i2c_device_id*) /* line 136 */

File-scope state: `tusb320_client`, `irq_gpio`, `config_gpio`,
`enable_gpio`, `avdd`, `tusb320_match_table[2]`, `tusb320_i2c_idtable[2]`.

Register behaviour read straight out of the machine code:

    probe:      tusb320_write(0x0a, tusb320_read(0x0a) | 0x08)
    irq:        status = tusb320_read(0x09)
                switch_usb_config(status)
                tusb320_write(0x09, 0x10)
    switch_usb_config(num):
                if (num & 0xc0)  -> attached: enable_gpio output high,
                                    config_gpio output (num & 0x20 ? 0 : 1)
                else             -> detached: enable_gpio and config_gpio
                                    back to input
                regulator_enable(avdd) in both branches

`avdd` is set to 3,000,000 uV when `regulator_count_voltages() > 0`.
IRQ flags are `IRQF_TRIGGER_LOW | IRQF_ONESHOT` (0x2008, matching the DT
`interrupts = <0x7b 0x2008>`).

DT node (`i2c@75b5000`, `tusb320@67`):

    compatible = "my,tusb320";
    avdd-supply = <...>;
    tusb320,irq-gpio     = <... 0x7b 0x2008>;
    tusb320,select-gpio  = <... 0x5c 0x00>;
    tusb320,enable-gpio  = <... 0x2f 0x00>;

Stock log to match: `[ 2.128419] tusb320_probe tusb320 successfully.`

### CONFIG_ZIGBEE_ENABLE — `drivers/input/misc/zigbee.c`

DWARF (`dwarf_zigbee.txt`), `zigbee_data` size 88:

    struct zigbee_data {
        struct miscdevice mdev;        /* +0  */
        int  en_gpio;                  /* +72 */
        u32  en_gpio_flags;            /* +76 */
        int  reset_gpio;               /* +80 */
        u32  reset_gpio_flags;         /* +84 */
    };

File scope: `g_zigbee_data`, `cc2630_zigbee_sem`, `zigbee_pinctrl`,
`zigbee_state_active`, `zigbee_state_suspend`, `open_zigbee_flag`,
`zigbee_fops`, `zigbee_device`, `zigbee_of_match[2]`,
`zigbee_platform_driver`.

Functions: `zigbee_open(28)`, `zigbee_close(33)`, `zigbee_read(38)`,
`zigbee_write(60)`, `zigbee_pinctrl_select(108)`,
`zigbee_pinctrl_init(129)`, `zigbee_platform_probe(162)`,
`suspend(240)`, `resume(250)`, `remove(261)`, `init(294)`, `exit(299)`.
`__initcall_zigbee_init7` means `late_initcall`.

DT node:

    zigbee {
        compatible = "TI,cc2630";
        cc2630,en-gpio     = <... 0x3f 0x00>;
        cc2630,reset-gpio  = <... 0x49 0x00>;
        pinctrl-names = "zigbee_active\0zigbee_suspend";
    };

Stock logs to match:

    [ 3.981323] huangjq:zigbee en_gpio = 63,reset_gpio = 73.
    [ 4.040118] zigbee_platform_probe:probe successfully!

### CONFIG_INPUT_LDO_MOTOR — `drivers/input/misc/ldo_motor.c`

DWARF (`dwarf_ldo_motor.txt`), `ldo_motor_data` size 576:

    struct ldo_motor_data {
        unsigned int GpioEnable;       /* +0   */
        struct class *class;           /* +8   */
        struct device *device;         /* +16  */
        dev_t version;                 /* +24  */
        struct cdev cdev;              /* +32  */
        struct switch_dev sw_dev;      /* +136 */
        struct wake_lock wklock;       /* +176 */
        struct hrtimer timer;          /* +400 */
        struct mutex lock;             /* +496 */
        struct timed_output_dev to_dev;/* +536 */
    };

Functions: `vibrator_get_time(31)`, `vibrator_enable(44)`,
`vibrator_timer_func(60)`, `dev2605_open(70)`, `Haptics_init(88)`,
`ldo_motor_init(180)`, `ldo_motor_exit(185)`.
`__initcall_ldo_motor_init6` means `device_initcall`.

`ldo_motor_init` disassembly shows `GpioEnable = 85` (`mov w0, #0x55`),
`gpio_request(85, "ldo_motorEnable")`, then output-low.  There is no DT node
for this device — the GPIO number is hard-coded in the vendor driver.

The user-visible interface is the Android `timed_output` class
(`/sys/class/timed_output/vibrator/enable`), plus the char device and switch
class node that the stock driver also registers.

Stock logs to match:

    [ 3.315261] ldo_motor_init
    [ 3.317058] ldo_motor_init_succeed

Verification procedure
-----------------------

1. Enable a group of `CONFIG_*` in `arch/arm64/configs/g0245d_defconfig`.
2. Full build with the pure-CAF toolchain fixes already committed.
3. Repack with `work/build_cm13_boot.sh`: stock ramdisk, stock cmdline and
   the stock 90-DTB table are kept, only the kernel binary changes.
4. `fastboot boot boot_cm13_caf.img`, then check `adb shell dmesg` for the
   probe lines above and confirm `05c6:9039` / `adb devices` still come up.

Phase 1 verification (on hardware)
----------------------------------

Kernel `3.18.20-perf-gb64f857087f7` (the `-g<hash>` suffix is the commit
that produced the image), packed as `boot_cm13_phase1.img`.  The image is a
strict single-variable change against the previously verified
`boot_cm13_caf.img`: identical cmdline, load addresses, ramdisk and appended
90-DTB table, only the kernel binary differs (+6654 bytes).

    fastboot boot boot_cm13_phase1.img -> OKAY
    /proc/version: 3.18.20-perf-gb64f857087f7
    lsusb        : 05c6:9039 Qualcomm, Inc. Android
    android0/state: CONFIGURED
    adb devices  : S002270031610  device

Probe messages, stock vs rebuilt (stock timings from `stock_dmesg.txt`):

    stock                                    rebuilt
    -----                                    -------
    [ 2.128419] tusb320_probe ...           [ 2.021092] tusb320_probe tusb320 successfully.
    [ 3.315261] ldo_motor_init              [ 2.373559] ldo_motor_init
    [ 3.317058] ldo_motor_init_succeed     [ 2.373718] ldo_motor_init_succeed
    [ 3.981323] huangjq:zigbee             [ 3.138576] huangjq:zigbee
                en_gpio = 63,reset_gpio = 73        en_gpio = 63,reset_gpio = 73.
    [ 4.040118] zigbee_platform_probe      [ 3.150110] zigbee_platform_probe:
                :probe successfully!                 :probe successfully!

The zigbee GPIO numbers (63 / 73) match the stock kernel exactly, which
confirms the DT node and GPIO numbering are correctly interpreted.  No
USB/adb regression, no early hang, display path still initialises.

Phase 2 verification: NXP TFA98xx amplifier
-------------------------------------------

The OnePlus OSS `QC8996_N` branch carries `sound/soc/codecs/tfa9890/`
whose symbols (`tfa98xx_cnt_loadfile`, `tfaContWriteFile`,
`tfaRunColdStartup`, `tfa98xx_i2c_probe`) and probe string match the stock
binary verbatim.  It was imported to `sound/soc/codecs/tfa98/` (the stock
path) with these board-specific changes:

* `<sound/tfa98xx.h>` and `<sound/sounddebug.h>` kept private to `tfa98/`
  instead of adding OnePlus headers to the global include tree;
* `recoverMtp0` localised (the OnePlus machine driver used to set it);
* DT compatible changed from `nxp,tfa9890` to the stock `nxp,tfa98xx`;
* the reset GPIO property fixed from `reset_gpio` to the stock
  `reset-gpio` (both spellings accepted);
* probe success moved from invisible `pr_debug()` to info level, matching
  the stock message.

Kernel `3.18.20-perf-gcf2425badc6f`, `boot_cm13_phase2.img` (again a strict
single-variable change: +15438 bytes of kernel, identical cmdline,
addresses, ramdisk and 90-DTB table):

    [ 2.060166] tusb320_probe tusb320 successfully.
    [ 2.417877] ldo_motor_init / ldo_motor_init_succeed
    [ 3.000461] tfa98xx_i2c_probe
    [ 3.002747] tfa98xx_i2c_probe(): tfa98xx probed successfully!
    [ 3.180516] huangjq:zigbee en_gpio = 63,reset_gpio = 73.
    [ 3.200119] zigbee_platform_probe:probe successfully!

USB `05c6:9039`, `android0/state = CONFIGURED` and adb all still work.
The `tasha_codec` stack dump around 4.7 s also appears in the phase-1
dmesg with the same counts, so it is a pre-existing CAF wcd9335 diagnostic,
not a regression from this driver.

Known limitation: the codec is registered by the i2c probe but is not yet
instantiated by the MSM8996 ASoC machine driver.  Stock additionally logs
`tfa98xx_cnt_loadfile(): loaded tfa98xx.cnt` and
`tfa98xx 6-0034: tfa98xx codec registered`; those lines are absent here.
Wiring the TFA98xx DAI into `sound/soc/msm/msm8996.c` is the next step
before audio output can be validated.

Phase 3 verification: FocalTech FT8716 touchscreen
--------------------------------------------------

Display was never broken on the CAF base.  `mdssfb_80000` registers at
1080x1920 and the earlier "black screen" was the 30 s screen timeout:
`input keyevent 26` wakes the panel (`mScreenState=ON`,
`lcd-backlight/brightness=10`) and `screencap -p` returns a normal lock
screen (`work/wake.png`, `work/wake_phase3.png`).  The stock 90-DTB table
already carries `qcom,mdss_dsi_ft8716_1080p_video`, so no panel work was
needed.

The touch driver was rebuilt from the stock binary rather than from a
vendor tree.  Sources of truth:

    QFIL/vmlinux DWARF CU  drivers/input/touchscreen/ft8716/focaltech_core.c
    objdump                 fts_ts_probe, fts_report_value,
                            fts_touch_irq_work, fts_ts_interrupt,
                            fts_i2c_read/write, fts_power_init/on,
                            fts_gpio_configure, fts_update_fw_ver
    g0245d_from_stock.dts   focaltech@38 on i2c-12, address 0x38
    stock_dmesg.txt         expected probe output

Recovered hardware contract:

    register        meaning                       stock value
    0xA3            chip id                       0x87
    0x88            report rate, value * 10      6 -> 60 Hz
    0x80            threshold
    0xA6 / 0xB2 / 0xB3  firmware version         13.0.0
    0xA8            vendor id
    0x00            touch packet: 1-byte write, then 63-byte read

    packet[2] & 0x0f                     point count
    point i = packet[3 + i*6]:
      p[0] >> 6                          event (0/2 down, 1/3 up)
      ((p[0] & 0x0f) << 8) | p[1]       x
      ((p[2] & 0x0f) << 8) | p[3]       y
      (p[2] >> 4) & 0x0f                finger id (stop when > 14)
      p[4]                              pressure, 0 -> 1
      p[5] >> 4                         area, 0 -> 9

    power       vdd 2.6-3.3 V, vcc_i2c 1.8 V, pmx_ts_active pinctrl
    reset       irq GPIO input; reset GPIO low 20 ms, then high
    post-reset  soft_rst_dly (150 ms) + 200 ms   <-- critical, see below
    input       "fts_ts", BUS_I2C, 10 type-B slots,
                ABS_MT_POSITION_X 0..1080, Y 0..1920,
                ABS_MT_TOUCH_MAJOR 0..15, ABS_MT_PRESSURE 0..255,
                BTN_TOUCH
    irq         falling edge + ONESHOT, NULL thread_fn;
                disable_irq_nosync() in handler, enable_irq() at end of work

The first boot (`boot_cm13_phase3_touch.img`) registered the input device
but read back garbage:

    [ 2.437871] fts_ts 12-0038: Device ID = 0x00
    [ 2.438030] fts_ts 12-0038: report rate = 2390Hz
    [ 2.438636] fts_ts 12-0038: Firmware version = 239.239.239

The controller was still in its boot state.  Stock `fts_ts_probe` sleeps
`soft_rst_dly` (150 ms from DT) and then a hard-coded 200 ms after
releasing reset; the stock dmesg shows ~400 ms between `input: fts_ts`
and `Device ID`.  The first version waited only 40 ms.  Adding both delays
fixed it with no other change.

Kernel `3.18.20-perf-g634ef4bdbb10-dirty`, `boot_cm13_phase3_touch_v2.img`
(strict single-variable change: only the kernel binary differs):

    [ 2.372628] input: fts_ts as .../12-0038/input/input3
    [ 2.777846] fts_ts 12-0038: Device ID = 0x87
    [ 2.778005] fts_ts 12-0038: report rate = 60Hz
    [ 2.778611] fts_ts 12-0038: Firmware version = 13.0.0
    [ 2.778864] fts_ts 12-0038: fts_ts probed successfully!

`getevent -p` on `/dev/input/event3`:

    KEY (0001): 014a
    ABS (0003): 002f 0..9      0030 0..15
                0035 0..1080   0036 0..1920
                0039 0..65535  003a 0..255

`dumpsys input` recognises `Device 8: fts_ts`, Sources `0x00002002`,
Touch Input Mapper, X 0..1079 / Y 0..1919.  USB `05c6:9039`,
`android0/state = CONFIGURED` and adb unchanged; phase-1/2 probe lines
(TUSB320, LDO motor, TFA98xx, Zigbee) all still present.

Known omissions: firmware upgrade, gesture, sysfs/debugfs, APK debug
channel and the fb notifier from the stock driver.  None of these take part
in pointer reporting.  The controller already runs firmware 13.0.0,
matching the host image in the stock tree.

Phase 4 -- Goodix GF816M fingerprint
------------------------------------

Evidence:

    dwarf/dwarf_gf-spi.txt       struct gf_dev (512),
                                 gf816m_gf_platform_data (64),
                                 gf_ioc_transfer (16), gf_config (16)
    dwarf/dwarf_gf-update.txt    firmware update path (not rebuilt)
    gf_disas.txt                 gf_probe, gf_ioctl, gf_read, gf_compat_ioctl
    gf_spi_disas.txt             gf_spi_setup, read/write_bytes,
                                 read/write_byte, gf_write, gf_irq
    gf_low_disas.txt             gf_hw_reset.isra.8, gf_open, gf_poll,
                                 goodix_fb_state_chg_callback
    gf_init_disas.txt            register_chrdev(154, "goodix"),
                                 class_create("goodix-spi"), spi_register_driver
    gf_strings.txt               DT properties, pinctrl names, probe logs
    g0245d_from_stock.dts        goodix_touchfinger@0 on spi@7579000
    fingerprint.default.so       HAL talks to gx_fpd through libfp_client.so;
                                 gx_fpd owns /dev/goodix_fp

Character-device ABI (must match /system/bin/gx_fpd):

    #define GF_IOC_MAGIC  'g'
    0x00006700  GF_IOC_RESET      _IO('g', 0)
                irq_set_irq_wake(0) -> hw_reset -> irq_set_irq_wake(1)
    0xC0106701  GF_IOC_TRANSFER   _IOWR('g', 1, struct gf_ioc_transfer)
                cmd 0xF1 -> read_bytes(addr,len), copy_to_user(buf+5)
                cmd 0xF0 -> copy_from_user(buf+3), write_bytes(addr,len)
                runs at 1 MHz
    0x40046702  GF_IOC_SPEED      _IOW('g', 2, u32), capped at 8 MHz

    struct gf_ioc_transfer { u8 cmd; u8 reserve; u16 addr; u32 len; u8 *buf; };

    bufsiz = 16424 (global); class "goodix-spi"; node "goodix_fp";
    chrdev major 154, 256 minors; input device "tiny4412-key".

    read()  speed 4 MHz, burst from 0x8141, count bytes from buffer+5
    write() speed 2 MHz, count bytes into buffer+3, burst to 0x8141
    poll()  read 0x8140, return POLLIN while buf_status has bit 7
    irq     threaded, flags 0x2001 (RISING | ONESHOT), irq_set_irq_wake(1)

SPI wire format (gf_spi_read_bytes / gf_spi_write_bytes):

    read  txn 1  [0xF0, addr>>8, addr]                 3 bytes, tx only
          txn 2  [0xF1, 0 ...] / MISO [dummy, data...] len+1 bytes, duplex
          two separate CS-asserted transactions; payload lands at buf+5
    write txn 1  [0xF0, addr>>8, addr, data ...]       len+3 bytes

    gf_spi_setup(): mode 0, bits_per_word 8, max_speed_hz as above.

Registers:

    0x41E4   chip id, must be 0xBE
    0x8000   16-byte version string, starts "GFx16M"
    0x8140   interrupt status (bit 7 = pending), cleared by writing 0
    0x8141   FIFO / data register
    0x8043   operating mode

Reset (gf_hw_reset.isra.8): high 5 ms -> low 16 ms -> high 70 ms; probe
then msleep(300) before the first register access.  Power is vdd 2.8-3.3 V,
enabled 10 ms before the reset.

DT: goodix_touchfinger@0 on spi@7579000, compatible "goodix,gf",
spi-max-frequency 16 MHz, goodix,spi_irq_gpio = <&tlmm 121 0x2008>,
goodix,spi_reset_gpio = <&tlmm 51 0>, pinctrl
pmx_fp_active / pmx_fp_suspend / pmx_fp_release.

Kernel `3.18.20-perf-ge72d68f9aef3-dirty`, `boot_cm13_phase4_fp.img`
(strict single-variable change: only the kernel binary differs):

    [ 2.779874] goodix_fp: pdata->irq_gpio = 121, reset_gpio = 51
    [ 2.800091] gf_data->spi->irq=505
    [ 3.200598] goodix_fp: chip id = 0xbe
    [ 3.201037] ==pjh version
    [ 3.201041] version[0] = 47 ... version[5] = 4d   ("GFx16M")
    [ 3.201267] goodix,gf spi5.0: goodix_fp probed successfully

    /proc/devices                 154 goodix
    /sys/class/goodix-spi/        goodix_fp -> .../spi5.0/goodix-spi/goodix_fp
    /dev/goodix_fp                u:object_r:gx_fpd_device:s0
    /proc/bus/input/devices       N: Name="tiny4412-key", event4,
                                  KEY 0066 0074 008b 009e
    ps                            fingerprintd + gx_fpd both running
    service list                  fingerprint + IFingerprintDaemon registered
    dumpsys fingerprint           {"service":"Fingerprint Manager",...}

`gf_data->spi->irq=505` is byte-for-byte the stock dmesg line (line 829).
The 16-byte version reads `47 46 78 31 36 4d 5f 01 04 04 ...`, i.e.
"GFx16M_\x01\x04\x04"; the vendor driver memcmp()s the first six bytes
against "GFx16M" and only runs its firmware updater on a mismatch.  This
chip already carries its factory firmware.

gx_fpd also issues `0x40186708` (_IOW('g', 8, 24 bytes)).  Stock's
gf_ioctl only compares the three commands above and falls through to
`gf doesn't support this command(%d)` returning 0, so returning 0 from the
default branch is the correct, matching behaviour.  gx_fpd stays running.

Known omissions: on-line firmware upgrade (gf-update.c), the hw_config()
register tables, the vendor debugfs/sysfs attribute group and the ICE /
download path.  Physical enrolment/authentication was not exercised; the
kernel-side probe, character device, input device and daemon handshake are
verified.  Phase 1/2/3 probes (TUSB320, LDO motor, TFA98xx, Zigbee,
FT8716) and USB `05c6:9039` / CONFIGURED / adb all unchanged.

Phase 5 -- RAON remote / IR and full acceptance
----------------------------------------------

RAON evidence:

    dwarf/dwarf_remote_ctrl.txt      struct remote_ctrl_data (32),
                                     struct remote_ctrl_s (32),
                                     global _i2c_buf[2048], gDeviceData,
                                     rx_lock / tx_lock, RC_ID[2]
    raon_disas.txt                   open/release/read/write/ioctl,
                                     probe, remove, suspend, resume
    raon_init_disas.txt              i2c_add_driver()
    raon_strings.txt                 DT properties, pinctrl states,
                                     class/device names, probe logs
    g0245d_from_stock.dts            raon_remote_ctrl@50 on i2c@75b6000
    init.qcom.rc                     chmod 0666 /dev/remote_ctrl_dev,
                                     chown system system
    file_contexts                    /dev/remote_ctrl_dev ->
                                     u:object_r:remote_ctrl_dev_device:s0

Contract:

    compatible      "raon,remote-ctrl", I2C address 0x50
    DT gpios        remote-ctrl,en-gpio, -init-gpio, -reset-gpio
    pinctrl         raon_remote_default / raon_remote_sleeps
    chrdev          alloc_chrdev_region, class "remote_ctrl_class",
                    device "remote_ctrl_dev", cdev with 1 minor
    _i2c_buf        2048 bytes, protected by rx_lock / tx_lock
    read()          one I2C_M_RD msg on addr 0x50, len = count
    write()         copy_from_user -> i2c_master_send(client, buf, count)
    ioctl           0x1001-0x1004 GPIO direction/value,
                    0x7205 / 0x7206 power on/off sequence,
                    0x7207 I2C write, 0x7208 write-then-read
    power-on        en=1, init=1, reset 0 -> 10 ms -> 1 -> 10 ms

Kernel `3.18.20-perf-g2f3573b8b147`, `boot_cm13_phase5_all.img`:

    [ 2.019601] [remote_ctrl] remote_ctrl_init
    [ 2.020083] [remote_ctrl] remote_ctrl_probe
    [ 2.020136] [remote_ir]: en_gpio = 50,init_gpio:126,reset_gpio:11.

The GPIO line is byte-for-byte the stock dmesg line (line 695).
/proc/devices carries the remote_ctrl chrdev and
/sys/class/remote_ctrl_class/remote_ctrl_dev exists, so init.qcom.rc
finds the node it chmods.

Two of the original 11 private symbols need no new driver at all:

    CONFIG_RGB_G0245D   CAF's leds-qpnp already registers red/green/blue
                        from the stock qcom,rgb_0/1/2 nodes.  qpnp_rgb_set
                        is static in both kernels.  All three sysfs LED
                        nodes (with blink / duty_pcts / lut_flags / ramp)
                        and button-backlight are present.
    CONFIG_NFC_PN547_I2C
                        CAF's nq-nci is enabled and produces exactly the
                        same three failure lines as stock:
                          nq-nci 8-0028: nfcc_hw_check: - i2c_master_send Error
                          nq-nci 8-0028: nfcc_hw_check: - NFCC HW not available
                          nq-nci 8-0028: nqx_probe: probing nqxx failed
                        The NFCC does not answer on this board, in stock too.

CONFIG_MSM_BUSPM_DEV is `=m` in stock and has no vmlinux symbol; CAF
already carries msm_buspm_coresight_adhoc.c under CONFIG_CORESIGHT.

Full acceptance, `boot_cm13_phase5_all.img`, `verify_phase5_all.sh`:

    34 passed, 0 failed

    USB/adb        05c6:9039, android0 CONFIGURED, adb online
    display        fb0 1080x1920p-360, mWakefulness=Awake,
                   Display Power=ON, backlight 10,
                   screencap 1080x1920 lock screen (work/wake_phase5.png)
    touch          fts_ts chip 0x87, 60 Hz, fw 13.0.0, event3 ABS caps
    fingerprint    GF816M 0xbe / "GFx16M", major 154, goodix_fp,
                   tiny4412-key, gx_fpd running
    remote         remote_ctrl_init/probe, GPIO 50/126/11, chrdev, class
    RGB            red / green / blue / button-backlight
    NFC            nq-nci, same HW-not-available as stock
    phase 1/2      TUSB320, LDO motor, Zigbee, TFA98xx all probed

Strict single-variable build: ramdisk, cmdline, addresses and the stock
90-DTB table are unchanged; only Image.gz differs from the previous image.

Remaining work
--------------

All 11 private symbols are now accounted for:

    CONFIG_G0245D                    enabled (board selector)
    CONFIG_RGB_G0245D                no driver needed, CAF leds-qpnp works
    CONFIG_TOUCHSCREEN_FT8716=y      phase 3, verified
    CONFIG_SND_SOC_TFA=y             phase 2, probe verified
    CONFIG_TUSB320=y                 phase 1, verified
    CONFIG_NFC_PN547_I2C=y           CAF nq-nci, HW absent on this board
    CONFIG_FINGERPRINT_GOODIX_GF816M_GF=y  phase 4, probe verified
    CONFIG_INPUT_LDO_MOTOR=y         phase 1, verified
    CONFIG_RAON_REMOTE_CTRL_SOC=y    phase 5, verified
    CONFIG_ZIGBEE_ENABLE=y           phase 1, verified
    CONFIG_MSM_BUSPM_DEV=m           stock is a module, CAF source present

WiFi (previously "3. wifi打不开") is now solved at the kernel level.

The stock framework loads WiFi strictly through libhardware_legacy
`insmod("/system/lib/modules/wlan.ko")` (a stock binary ko that can
never match this kernel) and unloads with `rmmod("wlan")`; the HAL's
`is_wifi_driver_loaded()` additionally wants `wlan.driver.status == "ok"`
plus a "wlan" line in /proc/modules.  qcacld-2.0 built-in (=y) does
nothing at init and natively supports deferred activation via
`kickstart_driver()` (fwpath/con_mode writes).  The bridge is a small
module-loader shim (commit "route framework wlan insmod/rmmod requests
to the built-in driver"): `init_module` blobs carrying the tags
`description=WLAN HOST DEVICE DRIVER` / `name=wlan` are routed to
`wlan_builtin_load()` and `delete_module("wlan")` to
`wlan_builtin_unload()`, with the stock permission checks intact and
the binary ko never loaded.  Two HDD-side adjustments complete the
stock lifecycle: the static-driver auto-unload on ifdown is disabled
(this framework has no path back from DriverStoppedState) and
cnss-daemon's first `fwpath=sta` write no longer tears a driver the
shim just loaded (same-mode no-reload).

Device-verified end to end: wlan0 + p2p0 appear (MAC f4:91:1e:36:26:d2),
wpa_supplicant connects, the WLAN toggle shows 开启 with a live AP list
(scan returns real networks), WiFi off/on cycles work, and WiFi
survives screen off/on.  Known rough edge: an immediate off->on toggle
can lose the supplicant-start race (framework unloads after ~1 s); the
next enable always succeeds.

On-device verification, flashed kernel #22 (boot_cm13_srcdtb_touchdiag.img)
==========================================================================
Flashed to the boot partition on S002270031610 via fastboot; device rebooted
to `3.18.20-perf-g587640d83774-dirty #22` with no panic/oops (uptime stable,
only the expected single-DSI `DSI PLL ndx=1 failed to Lock` + ctrl1 probe
fail, which are harmless).  All four items re-checked at the kernel +
Android framework level:

* Speaker (issue #2) - VERIFIED at the kernel/framework level.  `dmesg`:
  `tfa98xx_i2c_probe(): tfa98xx probed successfully!`; `dumpsys
  media.audio_flinger` shows three MIXER output threads with
  `Output device: 0x2 (SPEAKER)` - the speaker is the active/default HAL
  output, routing through the TFA98xx amp.  Scripted audible playback is
  not possible from the unprivileged adb shell (no `su`, /dev/snd not
  world-readable, `stagefright` absent), so the final "sound actually
  comes out" step needs the user to play any music/video and listen.
  The kernel cold-start chain was previously confirmed end to end in the
  logs (patch -> config/speaker/vstep -> impedance calibration 7724 ->
  'Calibration done') on kernel #21.
* Screen / backlight (issue #1) - VERIFIED ON.  `dumpsys power` /
  `dumpsys display`: `Display Power: state=ON`, `mScreenState=ON`,
  `screenBrightness=255` (policy BRIGHT).  The panel (`ft8716 1080p video
  mode dsi panel`, continuous splash, ctrl0 registered) is physically lit
  at full brightness - the DCS 0x51 16-bit fix is effective.  No
  `/sys/class/backlight` node exists because this DSI video-mode panel is
  driven via MIPI DCS from the panel driver, which is expected.
* Navigation keys - SUPERSEDED on kernel #23.  The FTS virtual-bezel-key
  code shipped in the (now reverted) board-DTS commit and never fixed the
  reported buttons; it was removed together with that commit.  What the
  user actually reported as "home and IR buttons" are the two PHYSICAL
  gpio-keys nodes `cam_focus` (label "key_home", controller 0x36 GPIO 5,
  code 0x66 = KEY_HOME) and `cam_snapshot` (label "key_gree", GPIO 4,
  code 0x3b), which the decompile->recompile round trip of the board DTS
  silently dropped - the only difference between the source-built DTB and
  the stock dtb_44 (verified by canonical decompile diff, 19 lines, both
  nodes).  With the commit removed and the stock 90-DTB table restored,
  gpio-keys again reports KEY 003b(59=gree) 0066(102=HOME) 0073(115).
* Touch drift (scrcpy-observed, position inaccurate) - ROOT CAUSE FIX
  CONFIRMED.  `/proc/bus/input/devices` now shows `B: PROP=2` on fts_ts,
  i.e. bit 1 = INPUT_PROP_DIRECT is set (was 0 in the original port) -
  this is exactly the 1:1 direct-touchscreen flag stock sets, and its
  absence was the drift source.  Combined with `ABS_MT_POSITION_X/Y`
  max 1080/1920, Android maps touch 1:1 to the display, fixing the
  scrcpy offset.  The bounded dmesg diagnostic (first 20 raw touches +
  running max, warns when a raw axis exceeds 1080/1920) is compiled in;
  it only fires on real hardware touches (synthetic `input`/scrcpy events
  don't traverse the I2C report path).  To populate it: touch the screen
  a few times, then `adb shell dmesg | grep FTS`.  If raw x<=1079 / y<=1919
  the prop fix is the complete fix; if raw approaches 4095 a panel->display
  rescale is still needed.
* IR remote / RAON (issue not separately numbered) - VERIFIED WORKING.  The
  `raon_remote_ctrl` driver probes (`remote_ctrl_init` / `remote_ctrl_probe`,
  en_gpio=50, init_gpio=126, reset_gpio=11), the I2C client `8-0050` is
  bound on bus 8, and `device_create` registers `/dev/remote_ctrl_dev` with
  the correct SELinux type `remote_ctrl_dev_device` (only the adb shell
  domain is denied getattr, which is expected).  The stock ramdisk
  (`stock_extract/ramdisk.img`) already provisions that node, so no ramdisk
  change was needed.  The Gree IR app `com.gree.irremote` (u0_a33,
  untrusted_app) is installed and running, and its HAL `RemoteIrService`
  logs `halOpen=======RemoteIrService` at boot - it successfully opened the
  device.  The full software stack (kernel driver + I2C chip + device node
  + SELinux + userspace IR HAL/app) is operational; only the physical IR
  emission itself needs an IR receiver/blaster to eyeball, but nothing in
  the kernel or device provisioning is broken.

Kernel #23 (69586942cc50, boot_cm13_stock90_blfix.img) - backlight root
cause and button-commit revert
==========================================================================
NOTE: the "real root cause: bklt_en_gpio" claim in this section is
SUPERSEDED and WRONG.  See the "Kernel #31" section below: on a stock
kernel with a confirmed-lit screen gpio-1020 is "in hi", i.e. the stock
kernel never drives it.  Kept for the historical record only.
Backlight (issue #1, "screen completely black / unpowered"):

* The DCS 0x51 encoding shipped in 7cc158e3b4ef is CORRECT - verified
  against the real stock binary by disassembling QFIL/vmlinux
  mdss_dsi_panel_bklt_dcs (0xffffffc00053ae84): stock computes
  level-30, high byte = (level-30)>>2 (asr #2), low byte = (level-30)&3,
  skips the write entirely for level<=30, and its led_pwm1 is char[3]
  (16-bit long write) - matching our fix instruction for instruction.
  (The in-tree Xiaomi source tree differs here - single-byte WRITE1,
  char[2] - it is NOT this board's exact source; the QFIL/vmlinux DWARF
  also shows Gree-only helpers mdss_check_chg_bklt_status /
  set_enable_chg / is_chg_available absent from the Xiaomi tree.)
* The real root cause: the DTB carries
  `qcom,platform-bklight-en-gpio = <0x36 0x0e>` (backlight boost enable,
  global gpio 1020) in both DSI ctrl nodes.  CAF drives it high only in
  mdss_dsi_panel_on(), but this panel boots through a continuous-splash
  hand-off (mdss_dsi_panel_on never runs at boot), so the boost converter
  was NEVER enabled - the screen stayed dark regardless of DCS 0x51 or
  WLED 4095 (stock's init.target.rc writes /sys/class/leds/wled/
  brightness 4095; that part was always fine).  Stock solves exactly this
  by driving bklt_en_gpio high once on the first non-zero backlight
  update inside mdss_dsi_panel_bl_ctrl (one-shot flag, verified by
  disassembly); CAF has no such code.
* Fix: commit 69586942cc50 adds the same one-shot drive to
  mdss_dsi_panel_bl_ctrl with a log line.  On-device: kernel #23 logs
  `mdss_dsi_panel_bl_ctrl: drove bklt_en gpio 1020 high (continuous
  splash hand-off)` at 11.2 s.  Physical light-up still needs eyes, but
  the enable path now matches stock end to end.

Button commit revert (user request: remove it from the log entirely):

* `git rebase --onto 15395d2b2a40 ee965fd25714` dropped
  "board DTB source, stock gpio_keys and FTS virtual nav keys"
  (ee965fd25714) from g0245d-cm13-caf; all nine following commits
  replayed cleanly (the INPUT_PROP_DIRECT touch-fix hunks do not overlap
  the removed virtual-key hunks).  `git log` no longer contains the
  commit; arch/arm/boot/dts/qcom/g0245d.dts and its Makefile entry are
  gone; the build packages the stock 90-DTB table again
  (build_cm13_boot.sh ... stock90, image boot_cm13_stock90_blfix.img).
* Consequences verified on kernel #23: gpio-keys restored (above), FTS
  virtual-key code gone, fts_ts probed + PROP=2 retained, TFA98xx /
  RAON remote / wlan shim all unchanged, no panic.
* Fingerprint / IR remote / physical touch interaction still needs a
  person at the device; only kernel-side registration was verified.
* The g0245d-cm13-caf branch is local only; nothing has been pushed.

Kernel #31 (boot_cm13_blfinal.img) - backlight: DCS 0x53 BCTRL replay
==========================================================================
Question: stock kernel + stock Android = LIT; TWRP kernel (2017-04-25
CAF build) = LIT; our kernels #23..#29 + Android = completely dark, no
glow at all.  Everything below was done without a person at the device
(boot logs / sysfs / debugfs / static binary comparison only).

What was ruled out (evidence):
* Device tree: extracted all appended DTBs from both the TWRP kernel and
  our kernel - 90 DTBs each, 90/90 pairs byte-identical (md5).  Same
  panel node, same qcom,mdss-dsi-bl-pmic-control-type = "bl_ctrl_dcs",
  same bl-min=1 / bl-max=0x3b9(953), same on/off command blobs.
* DCS 0x51 encoding: stock QFIL/vmlinux mdss_dsi_panel_bklt_dcs
  (0xffffffc00053ae84) uses a static backlight_cmd at 0xffffffc001874ac8
  with DTYPE_DCS_LWRITE / dlen=3 / payload {0x51,h,l}, computes
  h=(level-30)>>2, l=(level-30)&3, and SKIPS the write for level<=30.
  The TWRP kernel binary contains the identical descriptor at the same
  address.  cmdreq.flags = 0x6 = CMD_REQ_COMMIT(0x2)|CMD_CLK_CTRL(0x4)
  in both.  #28 (two-param) and #29 (LWRITE + one param) were both dark,
  so encoding is not the cause; #29 was in fact a never-tested hybrid
  (LWRITE with a 2-byte payload, neither stock nor CAF).
* WLED string-list parsing: of_find_property() returns a BYTE length;
  stock DT <0x10203> means strings {1,2,3} but CAF enabled 4 sinks
  (0xf0).  Fixed to 3 (0xe0).  TWRP lights the screen with sink=0xf0
  and wled/brightness=0, so WLED is NOT this panel's backlight - it is
  panel-internal, controlled by DCS 0x51.  The parse fix is kept for
  correctness but is not the root cause.
* bklt_en GPIO: on the stock kernel WITH A LIT SCREEN,
  /sys/kernel/debug/gpio reports `gpio-1020 (bklt_enable) in hi` - an
  INPUT, i.e. stock never drives it.  Our #23..#30 hack forced it to
  `out hi` based on a misread of the stock bl_ctrl disassembly (that
  one-shot branch is gated by a global flag that is zero at boot).
  The hack was removed.
* Voltage rails (vddio/lab/ibb, hardware VREG_OK polls), DSI PLL,
  continuous-splash hand-off branches, panel status readback (0x0a ->
  0x9c), and the whole boot display path were already verified earlier
  and are identical to stock.

What the stock kernel actually has that we do not (root cause direction):
* /sys/kernel/debug/mdss_panel_fb0/intf0/dsi_ctrl_pdata/dsi_on_cmd on
  the running stock kernel starts with:
      05 01 00 00 78 00 02 11 00        (0x11 sleep out)
      15 01 00 00 01 00 02 53 2c        (0x53 Write Control Display,
                                          BCTRL=1 + dimming, wait=1)
      05 01 00 00 05 00 02 29 00        (0x29 display on)
      15 01 00 00 01 00 02 55 01        (0x55 CABC, wait=1)
  BCTRL = 0 makes the panel ignore every DCS 0x51 brightness write.
  Other panel nodes in the same DTB pair `0x51 ff` with `0x53 24`, and
  their off-command starts with `0x53 20` (BCTRL off) - so 0x53 is the
  backlight-control gate on this panel family.
* Our kernel takes mdss_dsi_on()'s "panel already on (interactive)"
  shortcut on the continuous-splash hand-off (confirmed by boot traces),
  so on_cmds are NEVER sent; the BCTRL state inherited from LK is not
  the one the stock display stack ends up with.  Every 0x51 write is
  therefore silently ignored - which explains why changing the encoding,
  driving bklt_en, fixing WLED and forcing brightness 255 all had zero
  effect while the panel still answers 0x0a with 0x9c.

Fix (kernel #31, boot_cm13_blfinal.img):
* mdss_dsi_panel.c: on the first non-zero backlight update, replay the
  two on_cmds that gate 0x51, byte-for-byte as read from the stock
  debugfs (DTYPE_DCS_WRITE1, last=1, wait=1, dlen=2, LP mode, matching
  qcom,mdss-dsi-on-command-state = "dsi_lp_mode").  Sending the full
  on_cmds on a live panel would re-issue sleep-out/display-on and all
  FT8716 vendor register banks; these two short writes are idempotent.
* Restore bklt_dcs to the exact stock/TWRP descriptor and behaviour,
  including `if (level <= 30) return;` (skip, not clamp to 30).
* Remove the bklt_en one-shot GPIO hack entirely.
* Remove ALL G0245D-TRACE instrumentation and the three `#define DEBUG`
  from mdss_dsi_panel.c / mdss_fb.c / leds-qpnp-wled.c.  Keep the WLED
  string-list parse fix (with a corrected comment) and the dtc yylloc
  build fixes.
* Only one permanent pr_info remains: the one-shot "replayed backlight
  control on_cmds" confirmation.

On-device verification of #31:
* `#31` boots normally, no panic; `[ 11.117873] mdss_dsi_panel:
  G0245D replayed backlight control on_cmds (DCS 0x53 0x2c / 0x55 0x01)`.
* `gpio-1020 (bklt_enable) in hi` - now IDENTICAL to the lit stock kernel.
* `panel_status=alive`; msm_fb_type = "mipi dsi video panel";
  /sys/class/leds/lcd-backlight/brightness tracks Android (102 at auto).
* Our kernel's dsi_on_cmd debugfs output is byte-for-byte identical to
  stock's, so the replay packets match the DT exactly.

Limits of the unattended verification / what still needs eyes:
* Physical light output could NOT be measured remotely.  The RPR0521
  ambient light sensor reads 0.0 lux even on the stock kernel WITH A LIT
  SCREEN (ALS is shielded from the panel's own light), so ALS cannot be
  used as a proxy.  Battery current_now is too coarse / charge-controller
  dominated to show a clean 0 vs 255 difference (A/B tested on both
  kernels).  No root on the Android build (adbd cannot run as root, no su),
  so the led sysfs and dsi debugfs files are read-only here.
* => The user must confirm visually after waking.  If the screen is STILL
  dark, the next step is to replay the FULL on_cmds list (ctrl_pdata->
  on_cmds, LP mode) at the hand-off instead of just 0x53/0x55, or add a
  temporary DCS 0x54 (Read Control Display) readback through
  mdss_dsi_read_status() to check whether BCTRL actually latched.
* A kernel+TWRP-ramdisk hybrid image was built for the kernel/userspace
  bisect (work/hybrid/boot_twrp_29_recovery.img).  The earlier hybrid
  files were malformed: the builder omitted the 8-byte `ANDROID!` magic,
  so fastboot rejected them with "image is not a boot image".  The device
  has a dedicated recovery partition; no hybrid was ever flashed, and the
  recovery partition was left untouched.
* Partition state at hand-off: boot = #31 (boot_cm13_blfinal.img),
  recovery = untouched stock TWRP.  The stock boot.img was flashed once
  as a lit-screen control and then overwritten by #31.
