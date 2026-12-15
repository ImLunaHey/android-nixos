{ config, pkgs, oriolePermanent ? false, orioleSplit ? false, orioleStage2 ? false, orioleRemote ? false, orioleWifi ? false, orioleJoin ? false, orioleLive ? false,
  orioleCoreCheck ? false, orioleDeepTest ? false, orioleStateLab ? false, orioleInstalled ? false,
  orioleSlotWrite ? false, orioleTrial ? false, orioleReturnCheck ? false, oriolePersistenceCheck ? false, ... }:
assert orioleRemote -> orioleWifi && orioleJoin && orioleLive && (!orioleInstalled || orioleSlotWrite) && !orioleTrial && !orioleCoreCheck && !orioleDeepTest && !orioleStateLab;
assert oriolePermanent -> orioleSplit && orioleInstalled && orioleSlotWrite;
assert orioleSplit -> orioleStage2;
assert orioleStage2 -> orioleRemote && (oriolePermanent == orioleInstalled);
assert oriolePersistenceCheck -> orioleInstalled && orioleLive && !orioleSlotWrite && !orioleStateLab && !orioleCoreCheck && !orioleDeepTest;
assert orioleReturnCheck -> orioleTrial;
assert orioleTrial -> orioleLive && orioleJoin && !orioleInstalled && !orioleStateLab && !orioleCoreCheck && !orioleDeepTest;
assert orioleSlotWrite -> (orioleInstalled || orioleTrial) && orioleLive && !orioleStateLab && !orioleCoreCheck && !orioleDeepTest && !orioleReturnCheck;
let
  stage = config.boot.initrd.systemd;
  service = "oriole-ui.service";
  nl = pkgs.pkgsStatic.libnl;
  uiFlags = pkgs.lib.optionalString orioleWifi
    "-DORIOLE_WIFI -I${nl.dev}/include/libnl3"
    + pkgs.lib.optionalString orioleRemote " -DORIOLE_REMOTE"
    + pkgs.lib.optionalString oriolePermanent " -DORIOLE_PERMANENT"
    + pkgs.lib.optionalString orioleSplit " -DORIOLE_SPLIT"
    + pkgs.lib.optionalString orioleStage2 " -DORIOLE_STAGE2"
    + pkgs.lib.optionalString (orioleRemote && orioleInstalled && !oriolePermanent) " -DORIOLE_NETWORK_UPDATE"
    + pkgs.lib.optionalString orioleJoin " -DORIOLE_JOIN"
    + pkgs.lib.optionalString orioleLive " -DORIOLE_LIVE"
    + pkgs.lib.optionalString (orioleCoreCheck || orioleDeepTest) " -DORIOLE_CORE_CHECK"
    + pkgs.lib.optionalString orioleDeepTest " -DORIOLE_DEEP_TEST"
    + pkgs.lib.optionalString orioleReturnCheck " -DORIOLE_RETURN_CHECK"
    + pkgs.lib.optionalString orioleTrial " -DORIOLE_TRIAL"
    + pkgs.lib.optionalString orioleInstalled " -DORIOLE_INSTALLED"
    + pkgs.lib.optionalString oriolePersistenceCheck " -DORIOLE_PERSIST_CHECK"
    + pkgs.lib.optionalString orioleSlotWrite " -DORIOLE_SLOT_WRITE"
    + pkgs.lib.optionalString (orioleSlotWrite && orioleTrial) " -DORIOLE_ACK_TRIAL"
    + pkgs.lib.optionalString orioleStateLab " -DORIOLE_STATE_LAB";
  uiLibs = pkgs.lib.optionalString orioleWifi "-lnl-genl-3 -lnl-3"
    + pkgs.lib.optionalString orioleSlotWrite " -lmd";
  ui = if orioleLive && !orioleStage2 then rawUi.overrideAttrs (import ./wake/package.nix) else rawUi;
  rawUi = pkgs.pkgsStatic.stdenv.mkDerivation {
    name = "oriole-ui";
    src = builtins.path {
      path = ./.;
      name = "oriole-interface-source";
      filter = path: type: builtins.elem (baseNameOf path) ([
        "usb.c" "display.h" "touch.h" "interface.h" "bootstrap.h" "live.h" "watchdog.h" "live-ui.h" "panel-sleep.h" "check-live.h" "check-panel.h"
        "suspend.h" "check-suspend.h" "core-check.h" "deep-sleep.h"
        "font.py" "check-interface.c" "power.h" "wifi.h" "wifi-ui.h" "wifi-region.h" "check-wifi.h" "wifi-keys.h" "wifi-join.h"
      ] ++ pkgs.lib.optional orioleSplit "split.h"
        ++ pkgs.lib.optional oriolePermanent "permanent.h"
        ++ pkgs.lib.optional orioleRemote "network.h"
        ++ pkgs.lib.optionals (orioleStateLab || orioleInstalled) [ "state.h" "state-lab.h" ]
        ++ pkgs.lib.optionals (orioleTrial || orioleInstalled) [ "boot-once.h" "check-boot-once.h" ]
        ++ pkgs.lib.optionals orioleTrial [
          "storage-check.h" "storage-params.h" "slot-read.h" "slot-plan.h" "trial.h"
        ]
        ++ pkgs.lib.optionals orioleInstalled [
          "storage-check.h" "storage-params.h" "installed.h" "slot-read.h"
          "slot-plan.h" "slot-success.h" "slot-lab.h" "check-slot.h"
        ] ++ pkgs.lib.optionals (orioleTrial && orioleSlotWrite) [ "slot-success.h" "check-slot.h" ]
        ++ pkgs.lib.optional orioleSlotWrite "slot-write.h");
    };
    nativeBuildInputs = [ (pkgs.python3.withPackages (p: [ p.pillow ])) ];
    buildInputs = [ pkgs.pkgsStatic.libdrm ] ++ pkgs.lib.optional orioleWifi nl
      ++ pkgs.lib.optional orioleSlotWrite pkgs.pkgsStatic.libmd;
    buildPhase = ''
      python3 font.py ${pkgs.dejavu_fonts}/share/fonts/truetype > font.h
      $CC -Os -Wall -Wextra -Werror -static -s \
        ${uiFlags} \
        -DORIOLE_RESTART_ONLY -DORIOLE_DISPLAY -DORIOLE_TOUCH -DORIOLE_UI \
        -I${pkgs.pkgsStatic.libdrm.dev}/include/libdrm usb.c -o oriole-ui -ldrm ${uiLibs}
    '';
    doCheck = true;
    checkPhase = ''
      $CC -O2 -Wall -Wextra -Werror -static \
        ${uiFlags} \
        -I${pkgs.pkgsStatic.libdrm.dev}/include/libdrm check-interface.c -o check -ldrm ${uiLibs}
      ./check
    '';
    installPhase = "install -Dm755 oriole-ui $out/bin/oriole-ui";
  };
  # Keep only the one NixOS stage-1 service and its runtime. No storage
  # discovery, generators, udev coldplug or switch to a real root.
  # Only the optional network images provision a login shell.
  image = pkgs.makeInitrdNG {
    name = "oriole-ui-initrd";
    # Compress together with the private module using legacy LZ4.
    compressor = "cat";
    extension = ".cpio";
    compressorArgs = [];
    contents = [
      { source = "${ui}/bin/oriole-ui"; target = "/init"; }
      { source = "${stage.package}/lib/systemd/systemd"; target = "/oriole-systemd"; }
      { source = "${stage.package}/lib/systemd/systemd-executor"; }
      { source = "${stage.package.util-linux.lib}/lib/libmount.so.1"; }
      { source = pkgs.writeText service stage.units.${service}.text; target = "/etc/systemd/system/${service}"; }
      { source = config.boot.initrd.osRelease; target = "/etc/initrd-release"; }
      { source = config.boot.initrd.osRelease; target = "/etc/os-release"; }
      { source = pkgs.writeText "hostname" config.networking.hostName; target = "/etc/hostname"; }
    ] ++ pkgs.lib.optionals orioleRemote [
      { source = "${pkgs.dropbear}/bin/dropbear"; target = "/bin/dropbear"; }
      { source = "${pkgs.curlMinimal.bin}/bin/curl"; target = "/bin/curl"; }
      { source = "${pkgs.cacert}/etc/ssl/certs/ca-bundle.crt"; target = "/etc/ssl/certs/ca-certificates.crt"; }
      { source = pkgs.writeText "passwd" ''
          root:x:0:0:root:/root:/bin/sh
          luna:x:1000:1000:Pixel:/home/luna:/bin/sh
        ''; target = "/etc/passwd"; }
      { source = pkgs.writeText "group" "root:x:0:\nluna:x:1000:\n"; target = "/etc/group"; }
      { source = pkgs.writeText "shells" "/bin/sh\n"; target = "/etc/shells"; }
    ] ++ pkgs.lib.optionals orioleWifi [
      { source = "${pkgs.wpa_supplicant}/bin/wpa_supplicant"; target = "/bin/wpa_supplicant"; }
      { source = "${pkgs.wireless-regdb}/lib/firmware/regulatory.db"; target = "/lib/firmware/regulatory.db"; }
      { source = "${pkgs.wireless-regdb}/lib/firmware/regulatory.db.p7s"; target = "/lib/firmware/regulatory.db.p7s"; }
    ] ++ pkgs.lib.optionals orioleJoin [
      { source = "${pkgs.busybox}/bin/busybox"; target = "/bin/busybox"; }
    ];
  };
in {
  networking.hostName = "oriole";
  networking.useDHCP = false;
  system.stateVersion = "26.05";
  boot.initrd.systemd.enable = true;
  boot.initrd.systemd.services.oriole-ui = {
    description = "Oriole touch interface";
    unitConfig.DefaultDependencies = false;
    serviceConfig = {
      ExecStart = "${ui}/bin/oriole-ui --session";
      StandardOutput = "null";
      StandardError = "null";
      Restart = "no";
    };
  };
  system.build.orioleInterface = if orioleStage2 then ui else image;
}
