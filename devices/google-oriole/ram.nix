{ config, modulesPath, pkgs, ... }:
let
  build = config.system.build;
  dtb = "exynos/google/gs101-oriole.dtb";
in
{
  imports = [
    "${modulesPath}/profiles/minimal.nix"
    "${modulesPath}/installer/netboot/netboot.nix"
  ];

  networking.hostName = "oriole";
  networking.useDHCP = false;
  system.stateVersion = "26.05";

  # The netboot module carries the entire Nix store in the initramfs.
  # Avoid automatic partition discovery and resume from local swap.
  boot.kernelPackages = pkgs.linuxPackages_latest;
  boot.kernelParams = [ "systemd.gpt_auto=0" "noresume" ];
  boot.initrd.includeDefaultModules = false;
  swapDevices = [ ];
  hardware.deviceTree.name = dtb;
  hardware.deviceTree.filter = "gs101-oriole.dtb";
  netboot.squashfsCompression = "zstd -Xcompression-level 3";

  # Separate lab artifacts for host-side inspection and diskless QEMU tests.
  # No Android boot headers, vendor ramdisk, slot selection or flash command.
  system.build.orioleLab = pkgs.runCommand "oriole-lab" {
    nativeBuildInputs = [ pkgs.dtc ];
  } ''
    mkdir "$out"
    cp ${build.kernel}/${config.system.boot.loader.kernelFile} "$out/Image"
    cp ${build.netbootRamdisk}/initrd "$out/initrd"
    cp ${config.hardware.deviceTree.package}/${dtb} "$out/oriole.dtb"
    test "$(fdtget "$out/oriole.dtb" / compatible | cut -d ' ' -f1)" = google,gs101-oriole
    echo 'init=${build.toplevel}/init ${toString config.boot.kernelParams}' > "$out/cmdline"
    cd "$out"
    sha256sum Image initrd oriole.dtb cmdline > SHA256SUMS
  '';
}
