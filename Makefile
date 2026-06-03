# cva6_fk33 — CVA6 over PCIe (XDMA) on the SQRL Forest Kitten 33.
#
# Targets:
#   make bitstream                # Build the FPGA bitstream
#   make program                  # Program the FPGA over JTAG (then reboot host)
#   make fw                       # Build hello-world firmware + bootrom hex
#   make clean                    # Remove build artifacts

# Board: SQRL Forest Kitten 33 (xcvu33p) with HBM.
VARIANT   := fk33
PART_NAME := xcvu33p-fsvh2104-2-e
DRAM_SIZE := 1G

BD_TCL   ?= $(CURDIR)/vivado/bd_fk33.tcl
XDC_FILE ?= $(CURDIR)/vivado/sqrl_fk33.xdc

# Where the CVA6 source tree lives. third_party/cva6 is a git submodule.
CVA6_DIR ?= $(CURDIR)/third_party/cva6

BUILD_DIR := build
BD_NAME   := cva6_fk33

BIT := $(BUILD_DIR)/$(BD_NAME)/$(VARIANT).runs/impl_1/design_1_wrapper.bit

# Which CVA6 config to synthesise. Selects an entry in core/Flist.cva6.
TARGET_CFG ?= cv64a6_imafdc_sv39

# CVA6 clock frequency (MHz). Heavy configs can't close at 100 MHz; the rest
# of the design (HBM, XDMA, peripherals) stays at its native rate.
ifeq ($(TARGET_CFG),cv64a6_imafdc_sv39)
    CPU_FREQ_MHZ ?= 50
else
    CPU_FREQ_MHZ ?= 100
endif

.PHONY: bitstream program fw clean
.SECONDARY:

bitstream: $(BIT)

$(BIT): $(BD_TCL) vivado/vivado.tcl $(XDC_FILE) vivado/shims/common_cells/registers.svh rtl/cva6_fk33_wrapper.v rtl/cva6_fk33_core.sv rtl/axi_uart16550.v rtl/axi_sifive_test.v rtl/axi_ctrl_regs.v sw/bootrom/bootrom.memh
	rm -rf $(BUILD_DIR)/$(BD_NAME)
	mkdir -p $(BUILD_DIR)
	cd $(BUILD_DIR) && \
	  vivado -nolog -nojournal -mode batch \
	    -source ../vivado/vivado.tcl \
	    -tclargs $(BD_NAME) $(VARIANT) $(PART_NAME) $(DRAM_SIZE) $(BD_TCL) $(CVA6_DIR) $(TARGET_CFG) $(XDC_FILE) $(CPU_FREQ_MHZ)

# Program over JTAG (requires the FK33's on-board USB JTAG or an external
# JTAG cable.)
$(BUILD_DIR)/vivado-program.tcl:
	mkdir -p $(dir $@)
	wget -O $@ https://raw.githubusercontent.com/olofk/edalize/refs/tags/v0.6.1/edalize/templates/vivado/vivado-program.tcl.j2

program: $(BIT) $(BUILD_DIR)/vivado-program.tcl
	cd $(BUILD_DIR) && \
	  vivado -quiet -nolog -nojournal -notrace -mode batch \
	    -source vivado-program.tcl -tclargs $(PART_NAME) ../$(BIT)

fw: sw/bootrom/bootrom.memh sw/hello/hello.bin

sw/bootrom/bootrom.memh sw/hello/hello.bin:
	$(MAKE) -C sw

clean:
	rm -rf $(BUILD_DIR)
	$(MAKE) -C sw clean
