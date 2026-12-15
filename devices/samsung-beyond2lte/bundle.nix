{ runCommand, python3, dtc, kmod, gzip, kernel, dtb, system, initrd, deviceTree, kernelParams }:
runCommand "beyond2lte-lab" {
  nativeBuildInputs = [ python3 dtc kmod gzip ];
  passthru = { inherit kernel system; };
} ''
  mkdir -p "$out"
  cp ${kernel}/Image "$out/Image"
  cp ${initrd}/initrd "$out/initrd"
  cp ${deviceTree}/${dtb} "$out/beyond2lte.dtb"
  cp ${kernel.configfile} "$out/kernel.config"
  cp -r ${kernel.modules}/lib "$out/lib"
  printf '%s\n' 'init=${system}/init ${builtins.concatStringsSep " " kernelParams}' > "$out/cmdline"
  cat > "$out/source.json" <<'EOF'
  ${builtins.toJSON {
    model = "SM-G975F";
    source = "https://github.com/omnipha/linux-samsung-s10-exynos9820";
    revision = kernel.sourceRevision;
    sourceArchiveHash = kernel.src.outputHash;
    kernelVersion = kernel.version;
    moduleVersion = kernel.modDirVersion;
    compiler = "${kernel.stdenv.cc.name}";
    testedOnHardware = false;
    androidBootImage = false;
  }}
  EOF
  python3 ${./validate.py} "$out"
  cd "$out"
  find . -type f ! -name SHA256SUMS -print0 | sort -z | xargs -0 sha256sum > SHA256SUMS
''
