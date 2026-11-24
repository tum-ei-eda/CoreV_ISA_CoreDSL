# ETISS validator regression

From this repository, validate both the Core-V top-level core and the shared
base at XLEN=64 with the same M2-ISA-R version used by CI:

```sh
python -m m2isar.frontends.coredsl2.parser top.core_desc -I rv_base \
  --output /tmp/corev-validation-model --infer-types --validate
python -m m2isar.frontends.coredsl2.parser tests/rv64_base_validator.core_desc \
  -I . -I rv_base --output /tmp/rv64-base-validation-model --infer-types --validate
```

Validation remains enabled. The pinned validator can still emit advisory
warnings about custom ETISS attributes and mixed-width/sign operations.

`etiss_validator_regression.c` checks register overflow, signed and unsigned
comparisons, negative branch immediates, CSR bit patterns, rounded halfword
products, SIMD lane selection, post-increment memory access widths, and
single-precision NaN boxing in double-width floating-point registers.

The rounded multiply tests include `Is3 == 0`, where the rounding contribution
is zero, as specified in the [CORE-V manual](https://docs.openhwgroup.org/projects/cv32e40p-user-manual/en/cv32e40p_v1.2.1/instruction_set_extensions.html).
Raw instruction encodings cover memory/SIMD forms independently of assembler
mnemonic support. Expected results are checked explicitly; a nonzero main
return alone is insufficient because ETISS reports normal CPU completion.

After building the `etiss_riscv_examples` CRT and installing ETISS with the
generated `RV32IMACFDXCoreV` plugin, run from this repository on Ubuntu 22.04:

```sh
COREV_TC=/absolute/path/to/corev-gcc
EXAMPLES=/absolute/path/to/etiss_riscv_examples
ETISS_INSTALL=/absolute/path/to/etiss-install
REGRESSION_WORK=$(mktemp -d)
"$COREV_TC/bin/riscv32-corev-elf-gcc" \
  -march=rv32im_zicsr_zifencei_xcvmem_xcvmac_xcvalu_xcvbi_xcvbitmanip \
  -mabi=ilp32 -O2 tests/etiss_validator_regression.c \
  -L"$EXAMPLES/build/riscv_crt0" \
  --specs="$EXAMPLES/etiss-semihost.specs" -T "$EXAMPLES/build/etiss.ld" \
  "$EXAMPLES/build/riscv_crt0/libetiss_crt0.a" \
  -o "$REGRESSION_WORK/regression"
sed "s|^vp.elf_file=.*|vp.elf_file=$REGRESSION_WORK/regression|" \
  "$EXAMPLES/build/install/ini/hello_world.ini" > "$REGRESSION_WORK/regression.ini"
cd "$REGRESSION_WORK"
timeout 5m "$ETISS_INSTALL/bin/bare_etiss_processor" -iregression.ini \
  --arch.cpu=RV32IMACFDXCoreV --jit.type=GCCJIT > run.log 2>&1
rg -Fx 'validator regression: PASS' run.log
```
