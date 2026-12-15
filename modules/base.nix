{ lib, ... }:
{
  # Shared OS policy. Kernels, firmware, boot and storage belong to devices.
  nixpkgs.hostPlatform = lib.mkDefault "aarch64-linux";
  nix.settings.experimental-features = [ "nix-command" "flakes" ];
}
