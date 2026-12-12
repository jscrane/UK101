#include <stdarg.h>

#include <SPI.h>
#include <SpiRAM.h>
#include <r65emu.h>
#include <r6502.h>
#include <acia.h>
#include <pia.h>
#include <ps2_raw_kbd.h>
#include <debugging.h>
#include <flash_filer.h>
#include <checkpoint_device.h>
#include <spiram.h>
#include <pwm_sound.h>

#include "config.h"
#include "screen.h"
#include "ukkbd.h"
#include "sprom.h"
#include "disk.h"

#if defined(UK101)
#include "roms/uk101/cegmonuk_32.h"
#include "roms/uk101/cegmonuk_16.h"
#include "roms/uk101/monuk02_32.h"
#include "roms/uk101/monuk02_16.h"
#include "roms/uk101/encoder.h"
#include "roms/uk101/toolkit2.h"
#include "roms/uk101/exmon.h"
#include "roms/uk101/basuk01.h"
#include "roms/uk101/basuk02.h"
#include "roms/uk101/basuk03.h"
#if defined(ORIGINAL_BASIC)
#include "roms/uk101/basuk04.h"
#elif defined(PREMIER_BASIC4)
#include "roms/uk101/premier_basic4.h"
#define basuk04 premier_basic4
#endif
#include "roms/uk101/premier_basic5.h"
#include "roms/uk101/premier_basic6.h"

prom tk2(toolkit2, 2048);
prom enc(encoder, 2048);
prom basic1(basuk01, 2048);
prom basic2(basuk02, 2048);
prom basic3(basuk03, 2048);
prom basic4(basuk04, 2048);
prom basic5(premier_basic5, 2048);
prom basic6(premier_basic6, 2048);

static sprom sproms[] = {
	sprom(cegmonuk_32, 2048),
	sprom(monuk02_32, 2048),
	sprom(cegmonuk_16, 2048),
	sprom(monuk02_16, 2048),
};
promswitch monitors(sproms, 4, 0xf800);

#else
#include "roms/ohio/syn600.h"
#include "roms/ohio/ohiomon.h"
#include "roms/ohio/cegmon_c2.h"
#include "roms/ohio/basohio01.h"
#include "roms/ohio/basohio02.h"
#if defined(OSI_BASIC)
#include "roms/ohio/basohio03.h"
#elif defined(OSI_BASIC_BUGFIX)
#include "roms/ohio/basohio03_bugfix.h"
#define basohio03 basohio03_bugfix
#endif
#include "roms/ohio/basohio04.h"

prom basic1(basohio01, 2048);
prom basic2(basohio02, 2048);
prom basic3(basohio03, 2048);
prom basic4(basohio04, 2048);

static sprom sproms[] = {
	sprom(syn600, 2048),
	sprom(ohiomon, 2048),
	sprom(cegmon_c2, 2048),
};
promswitch monitors(sproms, 3, 0xf800);
#endif

ram<> pages[RAM_PAGES];

flash_device tape("Tape", "ceg;m02;bas");
flash_device drive_a("A", "img;65d", readwrite), drive_b("B", "img;65d", readwrite), drive_c("C", "img;65d", readwrite), drive_d("D", "img;65d", readwrite);
checkpoint_device chk("Checkpoint");
disk disk(drive_a, drive_b, drive_c, drive_d);
disk_timer disk_timer;

#define TICK_FREQ	1000	// 1ms

flash_filer files(PROGRAMS, tape, drive_a, drive_b, drive_c, drive_d, chk);
ukkbd kbd;
ps2_raw_kbd keyboard(kbd);
screen screen;
Memory memory;
r6502 cpu(memory);
Arduino machine(cpu);
ACIA acia;
sound_sink &sound = machine.sound();
uint32_t cpu_speed = CLK_1MHZ;

static void file_status() {
	const char *filename = files.filename();
	screen.statusf("%s:%s", files.current().name(), filename? filename: "No file");
}

static void toggle_cpu_debugging() {
#if DEBUGGING & DEBUG_CPU
	static bool debug_cpu = false;

	debug_cpu = !debug_cpu;
	if (debug_cpu) {
		machine.set_cpu_debugging(debug_always);
		screen.status("CPU debugging on");
	} else {
		machine.set_cpu_debugging(debug_never);
		screen.status("CPU debugging off");
	}
#else
	screen.status("CPU debugging not available");
#endif
}

static void toggle_sound() {
#if defined(PWM_SOUND)
	static bool sound_enabled = false;

	sound_enabled = !sound_enabled;
	if (sound_enabled) {
		acia.register_write_data_bit_handler([](bool b) {
			sound.tone(b? 2400: 1200);
			machine.sleep(1000000/ BAUD_RATE);
		});
		screen.statusf("Sound on: %d baud", BAUD_RATE);
	} else {
		acia.register_write_data_bit_handler(nullptr);
		screen.status("Sound off");
		sound.off();
	}
#else
	screen.status("Sound not available");
#endif
}

static void toggle_cpu_speed() {
	if (cpu_speed == CLK_1MHZ) {
		cpu_speed = CLK_2MHZ;
		screen.status("2MHz");
	} else {
		cpu_speed = CLK_1MHZ;
		screen.status("1MHz");
	}
}

static void function_keys(uint16_t fn) {
	const char *filename = files.filename();

	switch (fn) {
	case F1:
		machine.reset();
		return;
	case F2:
		files.advance();
		break;
	case F2 | keys::MOD_CTRL:
		files.rewind();
		break;
	case F4:
		files.next_device();
		break;
	case F5:
		screen.clear();
		screen.status(screen.changeResolution());
		cpu.reset();
		return;
	case F6:
	case F6 | keys::MOD_SHIFT:
		if (!chk.save(fn & keys::MOD_SHIFT)) {
			screen.status("Checkpoint failed");
			return;
		}
		break;
	case F7:
		if (chk.filename() && !chk.restore()) {
			screen.status("Restore failed");
			return;
		}
		break;
	case F8:
		monitors.next();
		cpu.reset();
		return;
	case F9:
		toggle_sound();
		return;
	case F10:
		toggle_cpu_speed();
		return;
	case F10 | keys::MOD_CTRL:
		toggle_cpu_debugging();
		return;
	case F10 | keys::MOD_SHIFT:
		screen.statusf("%dHz", machine.current_speed());
		return;
	}
	file_status();
}

static void reset(bool sd) {

	keyboard.reset();
	screen.begin();
	files.reset();
	disk.reset();

	if (!sd) {
		DBG_EMU("No SD Card");
		screen.status("No SD Card");
	} else if (!files.start()) {
		DBG_EMU("Failed to open " PROGRAMS);
		screen.status("Failed to open " PROGRAMS);
	} else
		file_status();
}

void setup() {
	machine.begin();
	keyboard.begin();

	DBG_INI("RAM:   %dkB at 0x%04x", RAM_PAGES, RAM_BASE);
	for (unsigned i = 0; i < RAM_PAGES; i++)
		memory.put(pages[i], RAM_BASE + i * ram<>::page_size);

#if defined(USE_SPIRAM)
	DBG_INI("SpiRAM: %dkB at 0x%04x", SPIRAM_EXTENT / 1024, SPIRAM_BASE);
	memory.put(sram, SPIRAM_BASE, SPIRAM_EXTENT);
#endif

#if defined(UK101)
	memory.put(tk2, 0x8000);
	memory.put(enc, 0x8800);
	memory.put(basic5, 0x9000);
	memory.put(basic6, 0x9800);
#endif
	memory.put(basic1, 0xa000);
	memory.put(basic2, 0xa800);
	memory.put(basic3, 0xb000);
	memory.put(basic4, 0xb800);

	memory.put(disk, 0xc000);
	memory.put(disk_timer, 0xde00);
	machine.interval_timer(TICK_FREQ, []() { disk.tick(); });

	memory.put(screen, 0xd000);
	memory.put(kbd, 0xdf00);

	memory.put(acia, 0xf000, 0x0400);
	acia.register_read_data_handler([]() { return tape.read(); });
	acia.register_can_rw_handler([](void) { return tape.more()? 3: 2; });

	monitors.set(0);

	keyboard.register_fnkey_handler(function_keys);
	machine.register_pollable(keyboard);

	machine.register_reset_handler(reset);
	machine.reset();
}

void loop() {
	machine.run(cpu_speed);
}
