# Native stage 2. Firmware and hardware policy remain in the verified Oriole
# bootstrap. No bootloader installer, udev coldplug or storage discovery.
{ config, pkgs, lib, modulesPath, orioleUi, orioleSplit, oriolePermanent ? false, ... }:
let
  # Keep the authorized key under root ownership and isolate the writable home.
  login = (pkgs.writeShellScriptBin "oriole-login" ''
    export HOME=/home/luna/work
    cd "$HOME" || exit 1
    exec ${pkgs.bashInteractive}/bin/bash -l "$@"
  '') // { shellPath = "/bin/oriole-login"; };
in {
  imports = [ (modulesPath + "/profiles/minimal.nix") ];

  system.stateVersion = lib.mkDefault "26.05";
  boot.kernel.enable = false;
  boot.initrd.enable = false;
  boot.loader.grub.enable = false;
  boot.enableContainers = false;
  fileSystems."/" = { device = "rootfs"; fsType = "rootfs"; };
  swapDevices = [];
  services.udev.enable = false;
  services.timesyncd.enable = false;
  services.logind.enable = false;
  networking = {
    hostName = lib.mkDefault "oriole";
    useDHCP = false;
    dhcpcd.enable = false;
    resolvconf.enable = false;
    firewall.enable = false;
    usePredictableInterfaceNames = false;
  };
  users.mutableUsers = false;
  users.allowNoPasswordLogin = true; # No remote or console root account.
  users.users.luna = {
    uid = 1000;
    isNormalUser = true;
    group = "luna";
    home = "/home/luna";
    createHome = false;
    shell = login;
  };
  users.groups.luna.gid = 1000;
  environment.shells = [ login ];
  security.enableWrappers = false;
  systemd.services.systemd-sysctl.enable = false;
  security.sudo.enable = false;
  services.getty.autologinUser = null;
  nix.settings = {
    # Stock kernel lacks namespaces needed for sandboxed builds. Use
    # signed substitutes while keeping the builder sandbox mandatory.
    sandbox = true;
    max-jobs = 0;
    require-sigs = true;
    allowed-users = [ "root" "luna" ];
  };
  system.tools.nixos-generate-config.enable = false;
  system.tools.nixos-install.enable = false;
  system.tools.nixos-enter.enable = false;
  system.tools.nixos-rebuild.enable = false;
  system.tools.nixos-version.enable = true;

  boot.specialFileSystems."/dev".fsType = lib.mkForce "tmpfs";
  nixpkgs.flake.setFlakeRegistry = false;
  nixpkgs.flake.setNixPath = false;
  systemd.oomd.enable = false;
  # systemd still ships socket-activated units with services.udev off.
  # Leave hardware policy and /dev entirely to the Oriole service.
  systemd.sockets.systemd-udevd-control.enable = false;
  systemd.sockets.systemd-udevd-kernel.enable = false;
  systemd.sockets.systemd-udevd-varlink.enable = false;
  systemd.sockets.systemd-rfkill.enable = false;
  systemd.sockets.systemd-repart.enable = false;
  systemd.services.systemd-rfkill.enable = false;
  systemd.services.systemd-pstore.enable = false;
  systemd.services.systemd-user-sessions.enable = false;
  systemd.services.systemd-udevd.enable = false;
  systemd.services.systemd-udev-trigger.enable = false;
  systemd.services.systemd-modules-load.enable = false;
  systemd.services.systemd-random-seed.enable = false;

  boot.postBootCommands = ''
    set -eu
    mkdir -p /nix/var/nix/{db,profiles,gcroots,daemon-socket}
    if [ ! -e /nix/var/nix/.oriole-registered ]; then
      ${config.nix.package}/bin/nix-store --load-db < /registration
      ln -sfn /run/current-system /nix/var/nix/gcroots/oriole
      touch /nix/var/nix/.oriole-registered
    fi
    echo 'oriole: registered Nix store' > /dev/kmsg
  '';

  systemd.services.oriole-ui = {
    description = "Oriole display, touch and hardware monitor";
    wantedBy = [ "multi-user.target" ];
    unitConfig.DefaultDependencies = false;
    serviceConfig = {
      ExecStart = if orioleSplit then "${pkgs.coreutils}/bin/test -s /run/oriole-ui.pid"
                  else "/init --session";
      Type = if orioleSplit then "forking" else "simple";
      PIDFile = lib.mkIf orioleSplit "/run/oriole-ui.pid";
      StandardOutput = "null";
      StandardError = "null";
      Restart = "no";
    };
  };

  systemd.services.oriole-check = {
    description = "Check stage 2 and the Nix daemon as an ordinary user";
    after = [ "dbus.service" "nix-daemon.socket" "oriole-ui.service" ];
    requires = [ "dbus.service" "nix-daemon.socket" ];
    wantedBy = [ "multi-user.target" ];
    path = [ config.nix.package pkgs.systemd pkgs.coreutils ];
    serviceConfig = {
      Type = "oneshot";
      User = "luna";
      WorkingDirectory = "/home/luna/work";
      Environment = "HOME=/home/luna/work";
      RemainAfterExit = true;
      ExecStartPost = lib.mkIf orioleSplit "+${pkgs.coreutils}/bin/touch /run/oriole-online";
      StandardOutput = "kmsg";
      StandardError = "kmsg";
    };
    script = ''
      set -eu
      export HOME=/home/luna/work
      test "$(id -u)" = 1000
      nix --offline store info --store daemon
      nix-store --store daemon -q --hash "$(readlink -f /run/current-system)"
      ${lib.optionalString oriolePermanent ''
        test -w "$HOME"
        test "$(wc -c < /etc/machine-id)" = 33
        test "$(stat -c %d /nix)" = "$(stat -c %d "$HOME")"
        test "$(stat -c %d /)" != "$(stat -c %d "$HOME")"
        test -e /nix/var/nix/.oriole-registered
        if grep -aq linux,dummy-virt /sys/firmware/devicetree/base/compatible; then
          if [ -e "$HOME/.test" ]; then
            test "$(cat "$HOME/.test")" = "$(cat /etc/machine-id)"
            "$HOME/.nix-profile/bin/curl" --version
            echo "Oriole restored Nix profile and home"
          else
            nix --offline profile add ${pkgs.curlMinimal.bin}
            "$HOME/.nix-profile/bin/curl" --version
            cat /etc/machine-id > "$HOME/.test"
            echo "Oriole saved Nix profile and home"
          fi
        fi
      ''}
      systemctl is-active oriole-ui.service
      echo "Oriole stage 2 Nix daemon and store verified"
    '';
  };

  system.build = let
    contents = [
      { source = "${orioleUi}/bin/oriole-ui"; target = "/init"; }
      { source = "${config.system.build.toplevel}/init"; target = "/stage-2"; }
      { source = "${pkgs.dropbear}/bin/dropbear"; target = "/bin/dropbear"; }
      { source = "${pkgs.curlMinimal.bin}/bin/curl"; target = "/bin/curl"; }
      { source = "${pkgs.busybox}/bin/busybox"; target = "/bin/busybox"; }
      { source = "${pkgs.wpa_supplicant}/bin/wpa_supplicant"; target = "/bin/wpa_supplicant"; }
      { source = "${pkgs.wireless-regdb}/lib/firmware/regulatory.db"; target = "/lib/firmware/regulatory.db"; }
      { source = "${pkgs.wireless-regdb}/lib/firmware/regulatory.db.p7s"; target = "/lib/firmware/regulatory.db.p7s"; }
    ];
    closure = pkgs.closureInfo { rootPaths = map (item: item.source) contents; };
    payload = pkgs.runCommand "oriole-stage-2.tar.gz" { } ''
      set -o pipefail
      cp ${closure}/registration registration
      ln -s ${config.system.build.toplevel}/init stage-2
      sed 's,^/,,' ${closure}/store-paths > paths
      tar --format=gnu --sort=name --mtime=@1 --owner=0 --group=0 --numeric-owner \
        -cf - registration stage-2 -C / -T paths | gzip -1n > "$out"
    '';
    seed = pkgs.runCommand "oriole-system.tar.xz" { nativeBuildInputs = [ pkgs.xz ]; } ''
      set -o pipefail
      gzip -dc ${payload} | xz -T3 -4 --check=crc32 > "$out"
    '';
    localStart = pkgs.runCommand "oriole-local-start" {} ''
      digest=$(sha256sum ${seed} | cut -c1-64)
      substitute ${./local-start.sh} "$out" --replace-fail @digest@ "$digest" \
        --replace-fail @system@ ${config.system.build.toplevel}
    '';
    receiver = pkgs.runCommand "oriole-receive" {} ''
      digest=$(sha256sum ${payload} | cut -c1-64)
      limit=$(($(stat -c %s ${payload}) + 1))
      substitute ${./receive.sh} "$out" --replace-fail @digest@ "$digest" --replace-fail @limit@ "$limit"
    '';
    early = pkgs.makeInitrdNG {
      name = "oriole-split-initrd";
      compressor = "cat";
      compressorArgs = [];
      extension = ".cpio";
      contents = builtins.filter (x: x.target != "/stage-2") contents ++ [
        (if oriolePermanent then { source = localStart; target = "/local-start"; }
         else { source = receiver; target = "/receive"; })
        { source = "${pkgs.cacert}/etc/ssl/certs/ca-bundle.crt"; target = "/etc/ssl/certs/ca-certificates.crt"; }
        { source = pkgs.writeText "passwd" ''
            root:x:0:0:root:/root:/bin/sh
            luna:x:1000:1000:Pixel:/home/luna:/bin/sh
          ''; target = "/etc/passwd"; }
        { source = pkgs.writeText "group" "root:x:0:\nluna:x:1000:\n"; target = "/etc/group"; }
        { source = pkgs.writeText "shells" "/bin/sh\n"; target = "/etc/shells"; }
      ];
    };
  in {
    oriolePermanent = pkgs.runCommand "oriole-permanent" {} ''
      mkdir "$out"
      ln -s ${early}/initrd "$out/initrd"
      ln -s ${seed} "$out/system.tar.xz"
    '';
    orioleSplit = pkgs.runCommand "oriole-split" {} ''
      mkdir "$out"
      ln -s ${early}/initrd "$out/initrd"
      ln -s ${payload} "$out/payload.tar.gz"
    '';
    orioleRamdisk = pkgs.runCommand "oriole-full" {
      nativeBuildInputs = [ pkgs.cpio ];
      __structuredAttrs = true;
      unsafeDiscardReferences.out = true;
    } ''
      mkdir -p root/{nix/store,run,tmp,var/empty} "$out"
      cd root
      ln -s ../run var/run
      ${lib.concatMapStringsSep "\n" (item: ''
        mkdir -p ".$(dirname ${item.target})"
        ln -s ${item.source} .${item.target}
      '') contents}
      cp ${closure}/registration registration
      find . -exec touch -h -d @1 {} +
      find . -print0 | sort -z | cpio --quiet -o -H newc -R +0:+0 --reproducible --null > "$out/initrd"
      cd /
      # Include complete store objects, with their original modes and names.
      set -o pipefail
      sed 's,^/,,' ${closure}/store-paths | while read -r p; do find "$p" -print0; done | sort -zu |
        cpio --quiet -o -H newc -R +0:+0 --reproducible --null >> "$out/initrd"
    '';
  };
}
