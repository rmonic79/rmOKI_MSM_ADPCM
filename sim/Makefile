# This file is part of rmOKI_MSM_ADPCM, the OKI MSM5205 / MSM5218 / MSM6258 / MSM6295 / MSM6585 ADPCM speech chips in SystemVerilog.
# Copyright (c) 2026 Umberto Parisi (rmonic79)
#
# rmOKI_MSM_ADPCM is free software: you can redistribute it and/or modify it under the terms of the GNU General Public
# License as published by the Free Software Foundation, either version 3 of the License, or (at your option) any
# later version. It is distributed in the hope that it will be useful, but WITHOUT ANY WARRANTY; without even the
# implied warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the GNU General Public License for
# more details: LICENSE in the root of the repository, or <https://www.gnu.org/licenses/>.
#
# A commercial license, for use without the obligations of the GPL (for example in closed-source products), is
# available from the author, who can also be contacted for other licensing needs.

# sim/Makefile - the T1 bench (manufacturer gates and bench invariants, no reference model) and the lint.
#   make test   builds the bench with Verilator and runs it (22 checks, a few seconds)
#   make test_edge   builds and runs the two edge-case gates added in 1.1 (MSM6295: channel 4 at every clk / fosc ratio,
#               a phrase ending at the last byte of the ROM, a late rom_ok, CS rising together with WR; MSM6258: CS rising
#               together with WR); about a minute, exits non-zero on any FAIL
#   make lint   Verilator -Wall on every shell and on the lint-only wrappers, with the waivers of lint.vlt
#   make clean
# RM_BANCO is defined HERE and only here (SPECIFICATION section 3.7): a bench may compile the degenerate
# table, a release project may not. The T1 target uses the measured table anyway.

VERILATOR ?= verilator
RTL_DIR   := ../rtl
RTL       := $(RTL_DIR)/rmOKIADPCM_pkg.sv $(RTL_DIR)/rmOKIADPCM_core.sv $(RTL_DIR)/rmOKIADPCM_tick.sv \
             $(RTL_DIR)/rmOKIADPCM_enc.sv $(RTL_DIR)/rmOKI_ser.sv \
             $(RTL_DIR)/rmOKI_6258_bus.sv $(RTL_DIR)/rmOKI_6258_mem.sv $(RTL_DIR)/rmOKI_6295_voice.sv \
             $(RTL_DIR)/rmMSM5205.sv $(RTL_DIR)/rmMSM5218.sv $(RTL_DIR)/rmMSM6258.sv $(RTL_DIR)/rmMSM6295.sv $(RTL_DIR)/rmMSM6585.sv
RTL_LINT  := $(RTL) $(RTL_DIR)/rmOKIADPCM.sv
SHELLS    := rmMSM5205 rmMSM5218 rmMSM6258 rmMSM6295 rmMSM6585
WRAPS     := lw_6258sa lw_5218min lw_top_5205 lw_top_5218 lw_top_6258 lw_top_6295 lw_top_6585
LINTFLAGS := --lint-only -Wall --no-std --no-std-waiver -I$(RTL_DIR)
VFLAGS    := --cc --exe --build -j 0 -O3 -Wall -Wno-fatal -Wno-PINCONNECTEMPTY --no-timing --timescale 1ns/1ps \
             -I$(RTL_DIR) -DRM_BANCO -CFLAGS "-O2 -std=c++17" -LDFLAGS "-static -static-libgcc -static-libstdc++" \
             --top-module rm_t1 --prefix Vrm_t1
EFLAGS    := --cc --exe --build -j 0 -O3 -Wno-fatal -Wno-lint -Wno-style --no-timing --timescale 1ns/1ps \
             --x-assign 0 --x-initial 0 -I$(RTL_DIR) -CFLAGS "-O2 -std=c++17" -LDFLAGS "-static -static-libgcc -static-libstdc++"
RTL_6295  := $(RTL_DIR)/rmOKIADPCM_pkg.sv $(RTL_DIR)/rmOKIADPCM_core.sv $(RTL_DIR)/rmOKI_6295_voice.sv $(RTL_DIR)/rmMSM6295.sv
RTL_6258  := $(RTL_DIR)/rmOKIADPCM_pkg.sv $(RTL_DIR)/rmOKIADPCM_core.sv $(RTL_DIR)/rmOKIADPCM_tick.sv $(RTL_DIR)/rmOKIADPCM_enc.sv \
             $(RTL_DIR)/rmOKI_ser.sv $(RTL_DIR)/rmOKI_6258_bus.sv $(RTL_DIR)/rmOKI_6258_mem.sv $(RTL_DIR)/rmMSM6258.sv

.PHONY: test test_edge build lint clean

test: obj_dir/Vrm_t1
	./obj_dir/Vrm_t1

build: obj_dir/Vrm_t1

obj_dir/Vrm_t1: $(RTL) rm_t1.sv tb_t1.cpp lint.vlt
	$(VERILATOR) $(VFLAGS) --Mdir obj_dir lint.vlt $(RTL) rm_t1.sv tb_t1.cpp

test_edge: obj_edge6295/Vrm_edge6295 obj_edge6258/Vrm_edge6258
	@rc=0; ./obj_edge6295/Vrm_edge6295 || rc=1; ./obj_edge6258/Vrm_edge6258 || rc=1; exit $$rc

obj_edge6295/Vrm_edge6295: $(RTL_6295) rm_edge6295.sv tb_edge6295.cpp
	$(VERILATOR) $(EFLAGS) --top-module rm_edge6295 --Mdir obj_edge6295 $(RTL_6295) rm_edge6295.sv tb_edge6295.cpp

obj_edge6258/Vrm_edge6258: $(RTL_6258) rm_edge6258.sv tb_edge6258.cpp
	$(VERILATOR) $(EFLAGS) --top-module rm_edge6258 --Mdir obj_edge6258 $(RTL_6258) rm_edge6258.sv tb_edge6258.cpp

lint:
	for top in $(SHELLS); do echo "== lint $$top"; $(VERILATOR) $(LINTFLAGS) lint.vlt $(RTL_LINT) --top-module $$top || exit 1; done
	for top in $(WRAPS); do echo "== lint $$top"; $(VERILATOR) $(LINTFLAGS) -Wno-PINCONNECTEMPTY lint.vlt $(RTL_LINT) lint_wrap.sv --top-module $$top || exit 1; done

clean:
	rm -rf obj_dir obj_edge6295 obj_edge6258
