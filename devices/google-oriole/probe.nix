{ pkgsStatic, makeInitrdNG, makeModulesClosure, runCommand, kernel, kmod, dtc, gzip }:
let
  # Include the USB chain explicitly. No udev, storage modules or root disk.
  drivers = [
    "exynos_mailbox" "acpm_protocol" "clk_acpm" "sec_acpm"
    "max77759" "gpio_max77759" "tcpci_maxim" "phy_exynos5_usbdrd"
    "usb_f_acm" "g_serial"
  ];
  modules = makeModulesClosure {
    kernel = kernel.modules;
    firmware = runCommand "empty-firmware" { } "mkdir -p $out/lib/firmware";
    rootModules = drivers;
  };
  init = runCommand "oriole-init" { } ''
    substitute ${./probe-init.sh} "$out" --replace-fail '@drivers@' '${builtins.concatStringsSep " " drivers}'
    chmod +x "$out"
  '';
  ramdisk = makeInitrdNG {
    contents = [
      { source = init; target = "/init"; }
      { source = "${pkgsStatic.busybox}/bin"; target = "/bin"; }
      { source = "${kmod}/bin/modprobe"; target = "/sbin/modprobe"; }
      { source = "${modules}/lib/modules"; target = "/lib/modules"; }
    ];
  };
in
runCommand "oriole-probe" { nativeBuildInputs = [ dtc gzip ]; } ''
  mkdir "$out"
  cd "$out"
  gzip -n -1c ${kernel}/Image > Image.gz
  cp ${ramdisk}/initrd initrd
  cp ${kernel}/dtbs/exynos/google/gs101-oriole.dtb oriole.dtb
  test "$(fdtget oriole.dtb / compatible | cut -d ' ' -f1)" = google,gs101-oriole
  test -z "$(find ${modules}/lib/modules -name 'ufs*.ko*' -print -quit)"
  sha256sum Image.gz initrd oriole.dtb > SHA256SUMS
''
