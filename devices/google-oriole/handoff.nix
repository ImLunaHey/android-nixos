{ pkgsStatic, cpio, lz4, program ? ./handoff.c, name ? "oriole-handoff"
, restartOnly ? false, bootloaderMarker ? false, display ? false, touch ? false
, storageCheck ? false, slotCheck ? false, entryCheck ? false }:

assert bootloaderMarker -> restartOnly;
assert display -> restartOnly && !bootloaderMarker;
assert touch -> display;
assert entryCheck -> restartOnly && !display && !bootloaderMarker && !storageCheck;
assert slotCheck -> storageCheck;
assert storageCheck -> restartOnly && !display && !bootloaderMarker;

# Only build the generic ramdisk. No firmware in the Nix store.
pkgsStatic.stdenv.mkDerivation {
  inherit name;
  dontUnpack = true;
  nativeBuildInputs = [ cpio lz4 ];
  buildInputs = if display then [ pkgsStatic.libdrm ] else [];
  buildPhase = ''
    ${if display then "cp ${./display.h} display.h" else ""}
    ${if touch then "cp ${./touch.h} touch.h" else ""}
    ${if entryCheck then "cp ${./entry.c} entry.c" else ""}
    ${if slotCheck then ''
      cp ${./slot-read.h} slot-read.h
      cp ${./slot-plan.h} slot-plan.h
    '' else ""}
    ${if storageCheck then ''
      cp ${./storage-check.h} storage-check.h
      cp ${./storage-params.h} storage-params.h
      $CC -Wall -Wextra -Werror -static -I. ${./check-storage.c} -o check-storage
      ./check-storage
    '' else ""}
    $CC -Os -Wall -Wextra -Werror -static -s \
      ${if restartOnly then "-DORIOLE_RESTART_ONLY" else ""} \
      ${if bootloaderMarker then "-DORIOLE_BOOTLOADER_MARKER" else ""} \
      ${if entryCheck then "-DORIOLE_ENTRY_CHECK -I." else ""} \
      ${if slotCheck then "-DORIOLE_SLOT_CHECK" else ""} \
      ${if storageCheck then "-DORIOLE_STORAGE_CHECK -I." else ""} \
      ${if display then "-DORIOLE_DISPLAY -I. -I${pkgsStatic.libdrm.dev}/include/libdrm" else ""} \
      ${if touch then "-DORIOLE_TOUCH" else ""} \
      ${program} -o init ${if display then "-ldrm" else ""}
    chmod 0755 init
    touch -d @1 init
  '';
  installPhase = ''
    mkdir "$out"
    echo init | cpio -o -H newc --owner=0:0 --reproducible > init.cpio
    lz4 -l -9 init.cpio "$out/initrd.lz4"
  '';
}
