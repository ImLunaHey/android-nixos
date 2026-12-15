{
  description = "Native NixOS ports for the Google Pixel 6 and Samsung Galaxy S10+";

  inputs.nixpkgs.url = "github:NixOS/nixpkgs/nixos-unstable";

  outputs = { nixpkgs, ... }:
    let
      systems = [
        "aarch64-linux"
        "x86_64-linux"
        "aarch64-darwin"
      ];
      base = import ./modules/base.nix;
      beyond2lte = nixpkgs.lib.nixosSystem {
        modules = [ base ./devices/samsung-beyond2lte/ram.nix ];
      };
      oriole = nixpkgs.lib.nixosSystem {
        modules = [ base ./devices/google-oriole/ram.nix ];
      };
      arm = nixpkgs.legacyPackages.aarch64-linux;
      layoutCheck = arm.callPackage ./devices/google-oriole/shell/validator.nix {};
      fullUi = split: permanent: interface {
        inherit split permanent;
        installed = permanent;
        slotWrite = permanent;
        wifi = true;
        join = true;
        live = true;
        remote = true;
        stage2 = true;
      };
      makeFull = split: permanent: nixpkgs.lib.nixosSystem {
        modules = [ base ./devices/google-oriole/full.nix ];
        specialArgs.orioleSplit = split;
        specialArgs.oriolePermanent = permanent;
        specialArgs.orioleLayoutCheck = layoutCheck;
        specialArgs.orioleUi = fullUi split permanent;
      };
      full = makeFull false false;
      splitFull = makeFull true false;
      localFull = makeFull true true;
      interface = { permanent ? false, split ? false, stage2 ? false, remote ? false, wifi ? false, join ? false, live ? false, coreCheck ? false, deepTest ? false, stateLab ? false, installed ? false, slotWrite ? false, trial ? false, returnCheck ? false, persistenceCheck ? false }:
        (nixpkgs.lib.nixosSystem {
          modules = [ base ./devices/google-oriole/interface.nix ];
          specialArgs = {
            orioleStage2 = stage2;
            oriolePermanent = permanent;
            orioleSplit = split;
            orioleRemote = remote;
            orioleWifi = wifi;
            orioleJoin = join;
            orioleLive = live;
            orioleCoreCheck = coreCheck;
            orioleDeepTest = deepTest;
            orioleStateLab = stateLab;
            orioleInstalled = installed;
            orioleSlotWrite = slotWrite;
            orioleTrial = trial;
            orioleReturnCheck = returnCheck;
            oriolePersistenceCheck = persistenceCheck;
          };
        }).config.system.build.orioleInterface;
    in
    {
      nixosModules = {
        inherit base;
        default = base;
      };

      devShells = nixpkgs.lib.genAttrs systems (system:
        let
          pkgs = nixpkgs.legacyPackages.${system};
        in
        {
          default = pkgs.mkShell {
            packages = [
              pkgs.git
              pkgs.dtc
              pkgs.android-tools
            ];
          };
        });

      nixosConfigurations.oriole-ram = oriole;
      nixosConfigurations.beyond2lte-ram = beyond2lte;
      nixosConfigurations.oriole-full = full;
      nixosConfigurations.oriole-permanent = localFull;
      packages.aarch64-linux = {
        beyond2lte-kernel = beyond2lte.config.boot.kernelPackages.kernel;
        beyond2lte-lab = beyond2lte.config.system.build.beyond2lteLab;
        oriole-check-layout = layoutCheck;
        oriole-shell = import ./devices/google-oriole/shell/package.nix {
          pkgs = arm;
          bootstrap = fullUi true true;
        };
        oriole-permanent = localFull.config.system.build.oriolePermanent;
        oriole-split = splitFull.config.system.build.orioleSplit;
        oriole-full = full.config.system.build.orioleRamdisk;
        oriole-lab = oriole.config.system.build.orioleLab;
        oriole-interface = interface {};
        oriole-entry-check = oriole.pkgs.callPackage ./devices/google-oriole/handoff.nix {
          program = ./devices/google-oriole/usb.c;
          name = "oriole-entry-check";
          restartOnly = true;
          entryCheck = true;
        };
        oriole-local-entry = oriole.pkgs.callPackage ./devices/google-oriole/entry.nix { localRoot = true; };
        oriole-entry = oriole.pkgs.callPackage ./devices/google-oriole/entry.nix {};
        oriole-fastboot-check = interface {
          wifi = true; join = true; live = true; trial = true; returnCheck = true;
        };
        oriole-boot-trial = interface { wifi = true; join = true; live = true; trial = true; };
        oriole-ack-trial = interface {
          wifi = true; join = true; live = true; trial = true; slotWrite = true;
        };
        oriole-installed = interface { wifi = true; join = true; live = true; installed = true; };
        oriole-persistence-check = interface {
          wifi = true; join = true; live = true; installed = true; persistenceCheck = true;
        };
        oriole-installed-ack = interface {
          wifi = true; join = true; live = true; installed = true; slotWrite = true;
        };
        oriole-network-update = interface {
          wifi = true; join = true; live = true; installed = true; slotWrite = true; remote = true;
        };
        oriole-state-lab = interface { stateLab = true; };
        oriole-storage-check = oriole.pkgs.callPackage ./devices/google-oriole/handoff.nix {
          program = ./devices/google-oriole/usb.c;
          name = "oriole-storage-check";
          restartOnly = true;
          storageCheck = true;
        };
        oriole-slot-check = oriole.pkgs.callPackage ./devices/google-oriole/handoff.nix {
          program = ./devices/google-oriole/usb.c;
          name = "oriole-slot-check";
          restartOnly = true;
          storageCheck = true;
          slotCheck = true;
        };
        oriole-network = interface { wifi = true; join = true; live = true; remote = true; };
        oriole-live = interface { wifi = true; join = true; live = true; };
        oriole-core-check = interface { wifi = true; join = true; live = true; coreCheck = true; };
        oriole-deep-test = interface { wifi = true; join = true; live = true; deepTest = true; };
        oriole-wifi-join = interface { wifi = true; join = true; };
        oriole-wifi = interface { wifi = true; };
        oriole-handoff = oriole.pkgs.callPackage ./devices/google-oriole/handoff.nix { };
        oriole-restart = oriole.pkgs.callPackage ./devices/google-oriole/handoff.nix {
          program = ./devices/google-oriole/usb.c;
          name = "oriole-restart";
          restartOnly = true;
        };
        oriole-marker = oriole.pkgs.callPackage ./devices/google-oriole/handoff.nix {
          program = ./devices/google-oriole/usb.c;
          name = "oriole-marker";
          restartOnly = true;
          bootloaderMarker = true;
        };
        oriole-usb = oriole.pkgs.callPackage ./devices/google-oriole/handoff.nix {
          program = ./devices/google-oriole/usb.c;
          name = "oriole-usb";
        };
        oriole-display = oriole.pkgs.callPackage ./devices/google-oriole/handoff.nix {
          program = ./devices/google-oriole/usb.c;
          name = "oriole-display";
          restartOnly = true;
          display = true;
        };
        oriole-touch = oriole.pkgs.callPackage ./devices/google-oriole/handoff.nix {
          program = ./devices/google-oriole/usb.c;
          name = "oriole-touch";
          restartOnly = true;
          display = true;
          touch = true;
        };
        oriole-probe = oriole.pkgs.callPackage ./devices/google-oriole/probe.nix {
          inherit (oriole.config.system.build) kernel;
        };
      };
    };
}
