args @ { lib, buildLinux, fetchurl, llvmPackages, openssl, argsOverride ? { }, ... }:
let
  revision = "bc353555b73369c408ef60a458525eda30f6bc1a";
in
(buildLinux (args // {
  pname = "linux-beyond2lte-lab";
  version = "7.3.8";
  modDirVersion = "7.3.8-beyond2lte-lab";
  src = fetchurl {
    name = "linux-beyond2lte-${revision}.tar.gz";
    url = "https://codeload.github.com/omnipha/linux-samsung-s10-exynos9820/tar.gz/${revision}";
    hash = "sha256-Aa58qCXadC81QqyAOvVL7G3Z/oaLLCjub7hANyPsh8Y=";
  };
  # LLVM 17 from the port's guide is removed in our pinned Nixpkgs.
  # Pin the available compiler through flake.lock and record it in the bundle.
  stdenv = llvmPackages.stdenv;
  defconfig = "beyond2lte_defconfig";
  enableCommonConfig = false;
  autoModules = false;
  extraMakeFlags = [
    "LLVM=1"
    "HOSTCC=${llvmPackages.stdenv.cc}/bin/cc"
    "HOSTCXX=${llvmPackages.stdenv.cc}/bin/c++"
    "HOSTLD=${llvmPackages.lld}/bin/ld.lld"
    # The explicit LLD path bypasses the linker wrapper's runtime-path setup.
    # extract-cert/sign-file must still find the pinned OpenSSL at build time.
    "HOSTLDFLAGS=-fuse-ld=${llvmPackages.lld}/bin/ld.lld -Wl,-rpath,${lib.getLib openssl}/lib"
  ];
  structuredExtraConfig = with lib.kernel; {
    LOCALVERSION = freeform "-beyond2lte-lab";
    LOCALVERSION_AUTO = no;
    FHANDLE = yes;
    BLK_DEV_INITRD = yes;
    RD_GZIP = yes;
    EFI = yes;
    EFI_STUB = yes;
    EFIVAR_FS = no;
    PSTORE = no;
    EFI_VARS_PSTORE = option no;
    DEVTMPFS = yes;
    DEVTMPFS_MOUNT = yes;
    CGROUPS = yes;
    NAMESPACES = yes;
    USER_NS = yes;
    INOTIFY_USER = yes;
    EPOLL = yes;
    SIGNALFD = yes;
    TIMERFD = yes;
    SECCOMP = yes;
    SECCOMP_FILTER = yes;
    UNIX = yes;
    TMPFS = yes;
    TMPFS_POSIX_ACL = yes;
    SQUASHFS = yes;
    SQUASHFS_ZSTD = yes;
    OVERLAY_FS = yes;
    BLK_DEV_LOOP = yes;
    USB_GADGET = yes;
    USB_CONFIGFS = yes;
    USB_CONFIGFS_ACM = yes;
    # RAM-root lab: no storage transport, radios, camera or audio stack.
    # Optional child settings disappear when their parent is disabled;
    # validate.py still requires them absent/disabled in the resolved config.
    SCSI = no;
    SCSI_UFSHCD = option no;
    MMC = no;
    ATA = no;
    NVME_CORE = option no;
    MTD = no;
    USB_STORAGE = option no;
    USB_UAS = option no;
    BLK_DEV_DM = no;
    BLK_DEV_NBD = no;
    BLK_DEV_RAM = no;
    SWAP = no;
    HIBERNATION = option no;
    SUSPEND = no;
    WLAN = no;
    WIRELESS = no;
    BT = no;
    NFC = no;
    SOUND = no;
    MEDIA_SUPPORT = no;
    DRM_PANFROST = no;
    NVMEM_S10_CAM_EEPROM = option no;
    NVMEM_SYSFS = no;
    DEBUG_INFO = option no;
    DEBUG_INFO_NONE = yes;
    DEBUG_INFO_BTF = option no;
    DEBUG_INFO_DWARF5 = no;
    DEBUG_ATOMIC_SLEEP = no;
  };
  extraMeta.platforms = [ "aarch64-linux" ];
  extraPassthru.sourceRevision = revision;
} // argsOverride)).overrideAttrs (old: {
  postPatch = (old.postPatch or "") + ''
    # Disable physical storage and the Wi-Fi endpoint in the board DT too.
    cat >> arch/arm64/boot/dts/exynos/exynos9820-beyond2lte.dts <<'EOF'

    /* android-nixos RAM-root lab: no internal storage or radios. */
    &ufs { status = "disabled"; };
    &mmc2 { status = "disabled"; };
    &pcie_wifi { status = "disabled"; };
    EOF
  '';
})
