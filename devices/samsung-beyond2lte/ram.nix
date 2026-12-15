{ config, lib, modulesPath, pkgs, ... }:
let
  baseKernel = pkgs.callPackage ./kernel.nix { };
  kernel = config.boot.kernelPackages.kernel;
  dtb = "exynos/exynos9820-beyond2lte.dtb";
in
{
  imports = [
    "${modulesPath}/profiles/minimal.nix"
    "${modulesPath}/installer/netboot/netboot.nix"
  ];

  networking.hostName = "beyond2lte-lab";
  networking.useDHCP = false;
  networking.wireless.enable = false;
  system.stateVersion = "26.05";
  boot.kernelPackages = pkgs.linuxPackagesFor baseKernel;
  boot.kernelParams = [
    "console=tty0" "console=ttyGS0,115200"
    "systemd.gpt_auto=0" "rd.systemd.gpt_auto=0" "noresume"
  ];
  boot.initrd.includeDefaultModules = false;
  # systemd's generic initrd requests efivarfs even though this kernel
  # deliberately excludes persistent EFI-variable access.
  boot.initrd.availableKernelModules = lib.mkForce [ "autofs" "squashfs" "overlay" ];
  boot.initrd.compressor = "gzip";
  boot.initrd.compressorArgs = [ "-n" "-1" ];
  boot.supportedFilesystems = lib.mkForce [ "squashfs" "overlay" "tmpfs" ];
  boot.swraid.enable = false;
  swapDevices = [ ];
  hardware.enableRedistributableFirmware = false;
  hardware.firmware = lib.mkForce [ ];
  hardware.deviceTree.name = dtb;
  hardware.deviceTree.filter = "exynos9820-beyond2lte.dtb";
  netboot.squashfsCompression = "zstd -Xcompression-level 3";
  # The board defconfig uses single-threaded squashfs decompression. NixOS's
  # netboot module adds threads=multi based on version alone; omit that option.
  fileSystems."/nix/.ro-store" = lib.mkForce {
    fsType = "squashfs";
    device = "../nix-store.squashfs";
    options = [ "loop" ];
    neededForBoot = true;
  };
  services.udisks2.enable = false;
  services.openssh.enable = false;
  systemd.sleep.settings.Sleep = {
    AllowSuspend = false;
    AllowHibernation = false;
    AllowHybridSleep = false;
    AllowSuspendThenHibernate = false;
  };
  services.logind.settings.Login = {
    HandleLidSwitch = "ignore";
    HandlePowerKey = "ignore";
    IdleAction = "ignore";
  };
  environment.systemPackages = with pkgs; [ dtc usbutils ];

  # Physical lab console only. No SSH server or network authentication bypass.
  services.getty.autologinUser = "root";
  systemd.services.beyond2lte-usb-console = {
    description = "SM-G975F RAM lab USB serial console";
    wantedBy = [ "multi-user.target" ];
    requires = [ "sys-kernel-config.mount" ];
    after = [ "sys-kernel-config.mount" ];
    before = [ "serial-getty@ttyGS0.service" ];
    path = with pkgs; [ coreutils dtc ];
    serviceConfig = { Type = "oneshot"; RemainAfterExit = true; };
    script = builtins.readFile ./usb-console.sh;
  };
  systemd.services."serial-getty@ttyGS0" = {
    overrideStrategy = "asDropin";
    wantedBy = [ "multi-user.target" ];
    requires = [ "beyond2lte-usb-console.service" ];
    after = [ "beyond2lte-usb-console.service" ];
  };
  environment.etc."issue".text = ''
    Samsung SM-G975F NixOS RAM lab — unverified on hardware
    Root console is local/USB only. Storage transports and radios are disabled.
  '';

  system.build.beyond2lteLab = pkgs.callPackage ./bundle.nix {
    inherit kernel dtb;
    system = config.system.build.toplevel;
    initrd = config.system.build.netbootRamdisk;
    deviceTree = config.hardware.deviceTree.package;
    kernelParams = config.boot.kernelParams;
  };
}
