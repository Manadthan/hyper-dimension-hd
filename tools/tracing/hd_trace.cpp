// Joue la ROM sans affichage avec le cœur de Mesen 2 et enregistre ce que font les deux processeurs.
// Un fichier .spc est accepté à la place de la ROM : seules les commandes end et audio servent alors.
//
//   hd_trace ROM SCÉNARIO DOSSIER
//
// Scénario : une commande par ligne, « # » pour un commentaire. Les images sont comptées depuis la mise sous tension.
//   end N                  dernière image
//   pad P A B BOUTONS      manette P (1 ou 2), images A à B incluses, p. ex. « Right+A »
//   shot N                 capture d'écran shot_N.png
//   pictures A B           empreinte de chaque ligne des images A à B dans pictures.bin : image u32, largeur u16, hauteur u16,
//                          puis, pour 239 lignes, FNV-1a sur 32 bits de ses mots BGR555 (0 pour une ligne absente)
//   dump N                 toutes les mémoires dans dump_N.bin (voir DUMPS)
//   snap A B PAS           WRAM $0000-$1FFF, I-RAM et BW-RAM dans snap.bin, toutes les PAS images ; et, à chaque
//                          interruption d'affichage du S-CPU, l'image, la graine aléatoire $62 et l'octet
//                          $3E, trame précédente pas finie, dans interruptions.bin
//   watch A B              journal des écritures de A à B (adresses canoniques en hexadécimal) dans watch.bin
//   poke N ADR VAL [C V]   force un octet à l'image N, seulement si l'octet C vaut V : expérience, pas une partie normale
//   audio                  son du jeu dans audio.wav (32 kHz stéréo, sans traitement)
//   sound                  journal du processeur sonore dans sound.bin, et sortie brute de la puce, avant tout mixage, dans
//                          samples.bin (mots de 16 bits, gauche puis droite)
//   fast                   n'enregistre pas l'exécution : images, mémoire et son seulement, sans autre différence
//   ram zeros|ones|random  contenu des RAM à la mise sous tension
//
// Sorties binaires, petit-boutistes, décrites près de leur écriture et lues par tools/tracing/traces.py.

#include "pch.h"
#include <cstdlib>
#include <map>
#include "Core/SNES/BaseCartridge.h"
#include "Core/SNES/Coprocessors/SA1/Sa1.h"
#include "Core/SNES/Input/SnesController.h"
#include "Core/SNES/SnesConsole.h"
#include "Core/SNES/SnesCpu.h"
#include "Core/SNES/SnesCpuTypes.h"
#include "Core/SNES/SnesMemoryManager.h"
#include "Core/SNES/SnesPpu.h"
#include "Core/Shared/BaseControlDevice.h"
#include "Core/Shared/BaseControlManager.h"
#include "Core/Shared/Emulator.h"
#include "Core/Shared/EmuSettings.h"
#include "Core/Shared/Audio/SoundMixer.h"
#include "Core/Shared/Interfaces/IAudioDevice.h"
#include "Core/Shared/Interfaces/IInputProvider.h"
#include "Core/Shared/Interfaces/INotificationListener.h"
#include "Core/Shared/MemoryOperationType.h"
#include "Core/Shared/MemoryType.h"
#include "Core/Shared/NotificationManager.h"
#include "Utilities/AutoResetEvent.h"
#include "Utilities/FolderUtilities.h"
#include "Utilities/PNGHelper.h"

namespace {

struct Range { uint32_t first, last; };
struct Snap { uint32_t first, last, step; };
struct Poke { uint32_t addr; uint8_t value; uint32_t guard; uint8_t expected; };

struct Scenario
{
	uint32_t end = 600;
	vector<uint16_t> pads[2];
	std::multimap<uint32_t, Poke> pokes;
	unordered_set<uint32_t> shots, dumps;
	vector<Snap> snaps;
	vector<Range> pictures, watches;
	RamState ram = RamState::AllZeros;
	bool audio = false, sound = false, fast = false;
};

constexpr uint32_t AudioRate = 32000; // cadence du DSP

class AudioCapture final : public IAudioDevice
{
	vector<int16_t> _samples;

public:
	void PlayBuffer(int16_t* buffer, uint32_t count, uint32_t, bool stereo) override
	{
		_samples.insert(_samples.end(), buffer, buffer + count * (stereo ? 2 : 1));
	}
	void Stop() override {}
	void Pause() override {}
	void ProcessEndOfFrame() override {}
	string GetAvailableDevices() override { return ""; }
	void SetAudioDevice(string) override {}
	AudioStatistics GetStatistics() override { return {}; }

	void Write(const string& path) const
	{
		uint32_t bytes = (uint32_t)(_samples.size() * 2), riff = bytes + 36, format = 16, second = AudioRate * 4;
		uint16_t head[] = { 1, 2 }, tail[] = { 4, 16 };
		std::ofstream out(path, ios::binary);
		out.write("RIFF", 4).write((char*)&riff, 4).write("WAVEfmt ", 8).write((char*)&format, 4).write((char*)head, 4);
		out.write((char*)&AudioRate, 4).write((char*)&second, 4).write((char*)tail, 4).write("data", 4).write((char*)&bytes, 4);
		out.write((const char*)_samples.data(), bytes);
	}
};

[[noreturn]] void Fail(const string& message)
{
	std::cerr << "hd_trace : " << message << std::endl;
	std::exit(1);
}

uint16_t ParseButtons(const string& text)
{
	static const char* names[] = { "A", "B", "X", "Y", "L", "R", "Select", "Start", "Up", "Down", "Left", "Right" };
	uint16_t mask = 0;
	stringstream parts(text);
	for(string part; std::getline(parts, part, '+');) {
		int found = -1;
		for(int i = 0; i < 12; i++) {
			if(part == names[i]) { found = i; }
		}
		if(found < 0) { Fail("bouton inconnu : " + part); }
		mask |= 1 << found;
	}
	return mask;
}

Scenario ParseScenario(const string& path)
{
	Scenario s;
	std::ifstream file(path);
	if(!file) { Fail("scénario illisible : " + path); }
	int number = 0;
	for(string line; std::getline(file, line);) {
		number++;
		line = line.substr(0, line.find('#'));
		stringstream in(line);
		string cmd;
		if(!(in >> cmd)) { continue; }
		uint32_t a = 0, b = 0, c = 0;
		if(cmd == "end") {
			in >> s.end;
		} else if(cmd == "pad") {
			string buttons;
			in >> c >> a >> b >> buttons;
			if(c < 1 || c > 2 || b < a || b > 10000000) { Fail("ligne " + std::to_string(number) + " : pad"); }
			vector<uint16_t>& pad = s.pads[c - 1];
			if(pad.size() <= b) { pad.resize(b + 1); }
			uint16_t mask = ParseButtons(buttons);
			for(uint32_t i = a; i <= b; i++) { pad[i] |= mask; }
		} else if(cmd == "shot") {
			in >> a; s.shots.insert(a);
		} else if(cmd == "dump") {
			in >> a; s.dumps.insert(a);
		} else if(cmd == "snap") {
			in >> a >> b >> c; s.snaps.push_back({ a, b, c ? c : 1 });
		} else if(cmd == "pictures") {
			in >> a >> b; s.pictures.push_back({ a, b });
		} else if(cmd == "watch") {
			in >> std::hex >> a >> b; s.watches.push_back({ a, b });
		} else if(cmd == "poke") {
			uint32_t guard = 0, expected = 0;
			in >> a >> std::hex >> b >> c;
			if(!in.fail() && !(in >> guard >> expected)) { guard = 0; in.clear(); }
			s.pokes.insert({ a, { b, (uint8_t)c, guard, (uint8_t)expected } });
		} else if(cmd == "audio") {
			s.audio = true;
		} else if(cmd == "sound") {
			s.sound = true;
			continue;
		} else if(cmd == "fast") {
			s.fast = true;
			continue;
		} else if(cmd == "ram") {
			string kind;
			in >> kind;
			s.ram = kind == "ones" ? RamState::AllOnes : kind == "random" ? RamState::Random : RamState::AllZeros;
		} else {
			Fail("ligne " + std::to_string(number) + " : commande inconnue " + cmd);
		}
		if(in.fail()) { Fail("ligne " + std::to_string(number) + " : arguments de " + cmd); }
	}
	return s;
}

// Compteurs indexés par une clé de 64 bits non nulle, à adressage ouvert : une insertion par accès mémoire.
class Counter
{
	vector<uint64_t> _keys = vector<uint64_t>(1 << 20);
	vector<uint32_t> _counts = vector<uint32_t>(1 << 20);
	size_t _used = 0;

	size_t Find(uint64_t key) const
	{
		size_t mask = _keys.size() - 1;
		size_t i = (key * 0x9E3779B97F4A7C15ull) >> 20 & mask;
		while(_keys[i] && _keys[i] != key) { i = (i + 1) & mask; }
		return i;
	}

public:
	void Add(uint64_t key, uint32_t n = 1)
	{
		size_t i = Find(key);
		if(!_keys[i]) {
			if(++_used * 2 > _keys.size()) {
				vector<uint64_t> keys = std::move(_keys);
				vector<uint32_t> counts = std::move(_counts);
				_keys.assign(keys.size() * 2, 0);
				_counts.assign(keys.size() * 2, 0);
				_used = 0;
				for(size_t k = 0; k < keys.size(); k++) {
					if(keys[k]) { Add(keys[k], counts[k]); }
				}
				Add(key, n);
				return;
			}
			_keys[i] = key;
		}
		_counts[i] = std::min<uint64_t>(UINT32_MAX, (uint64_t)_counts[i] + n);
	}

	// Enregistrements : clé u64, compte u32.
	void Write(const string& path) const
	{
		std::ofstream out(path, ios::binary);
		for(size_t i = 0; i < _keys.size(); i++) {
			if(_keys[i]) {
				out.write((const char*)&_keys[i], 8);
				out.write((const char*)&_counts[i], 4);
			}
		}
	}
};

// Ramène les miroirs à une seule adresse : WRAM en $7E-$7F, I-RAM en $00:3000, BW-RAM en $40, registres en banque $00.
// La ROM garde l'adresse vue par le processeur (le jeu la lit en $00-$3F et en $C0-$FF).
uint32_t Canonical(bool sa1, uint32_t addr, uint32_t bwPage)
{
	uint32_t bank = addr >> 16, low = addr & 0xFFFF;
	if(!(bank & 0x40)) {
		if(low < 0x2000 && !sa1) { return 0x7E0000 | low; }
		if(low < 0x0800) { return 0x3000 | low; }
		if(low < 0x6000) { return low; }
		if(low < 0x8000) { return 0x400000 | ((bwPage * 0x2000 + low - 0x6000) & 0x3FFFF); }
	}
	return addr;
}
bool IsRom(uint32_t canonical) { return canonical >= 0xC00000 || (!(canonical & 0x400000) && (canonical & 0x8000)); }

class Tracer final : public IHdTrace, public INotificationListener, public IInputProvider
{
	struct Cpu
	{
		SnesCpuState* state = nullptr;
		vector<uint32_t> count = vector<uint32_t>(1 << 24);  // exécutions par adresse
		vector<uint8_t> modes = vector<uint8_t>(1 << 24);    // bit n : vu avec M/X = n, plus 4 en mode émulation
		vector<uint64_t> cycles = vector<uint64_t>(1 << 24); // durée, interruptions comprises dans l'instruction coupée
		uint32_t pc = 0;
		uint64_t start = 0;
		bool flow = false; // l'instruction précédente saute vers une adresse calculée, appelle ou retourne
	} _cpu[2];

	struct WatchRecord { uint64_t clock; uint32_t frame, pc, addr; uint8_t cpu, value; uint16_t scanline; };
	struct DmaRecord { uint32_t frame, pc, source, dest; uint16_t size; uint8_t channel, control, target, hdma; };
	static_assert(sizeof(WatchRecord) == 24 && sizeof(DmaRecord) == 24);

	Emulator& _emu;
	const Scenario& _s;
	string _dir;
	SnesConsole* _console = nullptr;
	uint32_t _frame = 0;
	Counter _edges, _access;
	vector<uint32_t> _romReaders = vector<uint32_t>(1 << 23); // premier lecteur de chaque octet, sans les DMA
	vector<WatchRecord> _watch;
	vector<DmaRecord> _dma;
	uint8_t _regs[0x4400] = {}; // dernières valeurs écrites par le S-CPU dans $2100-$43FF
	std::ofstream _snap, _nmi, _pictures, _sound, _samples;
	bool _done = false;

	static int Index(CpuType cpu) { return cpu == CpuType::Sa1 ? 1 : 0; }
	uint64_t Clock(int cpu) { return cpu ? _cpu[1].state->CycleCount : _console->GetMemoryManager()->GetMasterClock(); }
	uint32_t BwPage(int cpu)
	{
		return cpu ? _regs[0x2225] & 0x7F : _regs[0x2224] & 0x1F;
	}

	static bool IsFlow(uint8_t op)
	{
		switch(op) {
			case 0x20: case 0x22: case 0xFC:            // JSR, JSL, JSR (a,X)
			case 0x6C: case 0x7C: case 0xDC:            // JMP (a), JMP (a,X), JML [a]
			case 0x60: case 0x6B: case 0x40: return true; // RTS, RTL, RTI
			default: return false;
		}
	}

	uint32_t Word(uint32_t reg) const { return _regs[reg] | _regs[reg + 1] << 8; }

	void LogDma(uint8_t channels, bool hdma)
	{
		for(int ch = 0; ch < 8; ch++) {
			if(!(channels >> ch & 1)) { continue; }
			uint32_t base = 0x4300 + ch * 16;
			uint8_t control = _regs[base], target = _regs[base + 1];
			uint32_t source = Word(base + 2) | _regs[base + 4] << 16, size = Word(base + 5), dest = 0;
			if(!hdma) {
				uint32_t bytes = size ? size : 0x10000;
				if(target == 0x18 || target == 0x19) { dest = Word(0x2116); }
				if(target == 0x22) { dest = _regs[0x2121]; }
				if(target == 0x04) { dest = Word(0x2102); }
				if(target == 0x80) { dest = Word(0x2181) | (_regs[0x2183] & 1) << 16; }
				if(!(control & 0x08)) {
					uint32_t next = (control & 0x10) ? source - bytes : source + bytes;
					_regs[base + 2] = (uint8_t)next;
					_regs[base + 3] = (uint8_t)(next >> 8);
				}
				_regs[base + 5] = _regs[base + 6] = 0;
			}
			_dma.push_back({ _frame, _cpu[0].pc, source, dest, (uint16_t)size, (uint8_t)ch, control, target, hdma });
		}
	}

	void Screenshot(const string& path)
	{
		PpuFrameInfo info = _emu.GetPpuFrame();
		const uint16_t* in = (const uint16_t*)info.FrameBuffer;
		vector<uint32_t> out(info.Width * info.Height);
		auto expand = [](uint32_t c) { return c << 3 | c >> 2; };
		for(size_t i = 0; i < out.size(); i++) {
			uint32_t p = in[i];
			out[i] = 0xFF000000 | expand(p & 31) << 16 | expand(p >> 5 & 31) << 8 | expand(p >> 10 & 31);
		}
		PNGHelper::WritePNG(path, out.data(), info.Width, info.Height);
	}

	void Fingerprint()
	{
		constexpr uint32_t Lines = 239;
		PpuFrameInfo info = _emu.GetPpuFrame();
		const uint16_t* in = (const uint16_t*)info.FrameBuffer;
		struct { uint32_t frame; uint16_t width, height; uint32_t lines[Lines]; } record = { _frame, (uint16_t)info.Width, (uint16_t)info.Height, {} };
		for(uint32_t y = 0; y < Lines && y < info.Height; y++) {
			uint32_t hash = 0x811C9DC5;
			for(uint32_t x = 0; x < info.Width; x++) { hash = (hash ^ in[y * info.Width + x]) * 0x01000193; }
			record.lines[y] = hash;
		}
		_pictures.write((const char*)&record, sizeof(record));
	}

	void Append(std::ofstream& out, MemoryType type, uint32_t size)
	{
		ConsoleMemoryInfo mem = _emu.GetMemory(type);
		if(mem.Size == 0) {  // fichier .spc : ni SA-1, ni sauvegarde
			out.write(string(size, '\0').c_str(), size);
			return;
		}
		if(mem.Size < size) { Fail("mémoire absente"); }
		out.write((const char*)mem.Memory, size);
	}

	uint8_t& Ram(uint32_t addr)
	{
		if(addr >= 0x7E0000 && addr < 0x800000) { return ((uint8_t*)_emu.GetMemory(MemoryType::SnesWorkRam).Memory)[addr - 0x7E0000]; }
		if(addr >= 0x3000 && addr < 0x3800) { return ((uint8_t*)_emu.GetMemory(MemoryType::Sa1InternalRam).Memory)[addr - 0x3000]; }
		Fail("poke : seules la WRAM et l'I-RAM sont acceptées");
	}

	void EndOfFrame()
	{
		if(_done) { return; }
		if(_s.shots.count(_frame)) { Screenshot(_dir + "/shot_" + std::to_string(_frame) + ".png"); }
		for(const Range& r : _s.pictures) {
			if(_frame >= r.first && _frame <= r.last) { Fingerprint(); break; }
		}
		if(_s.dumps.count(_frame)) {
			// DUMPS : WRAM 128 Kio, I-RAM 2 Kio, BW-RAM 8 Kio, VRAM 64 Kio, CGRAM 512, OAM 544, registres écrits $2100-$43FF,
			// RAM du processeur sonore 64 Kio, registres du DSP 128, puis 17 mots : défilements X et Y des 4 plans, matrice du
			// mode 7, ses défilements et son centre, couleur fixe. Lu par tools/tracing/traces.py (Dump).
			std::ofstream out(_dir + "/dump_" + std::to_string(_frame) + ".bin", ios::binary);
			Append(out, MemoryType::SnesWorkRam, 0x20000);
			Append(out, MemoryType::Sa1InternalRam, 0x800);
			Append(out, MemoryType::SnesSaveRam, 0x2000);
			Append(out, MemoryType::SnesVideoRam, 0x10000);
			Append(out, MemoryType::SnesCgRam, 0x200);
			Append(out, MemoryType::SnesSpriteRam, 0x220);
			out.write((const char*)_regs + 0x2100, 0x2300);
			Append(out, MemoryType::SpcRam, 0x10000);
			Append(out, MemoryType::SpcDspRegisters, 0x80);
			const SnesPpuState& ppu = _console->GetPpu()->GetState();
			uint16_t words[17];
			for(int i = 0; i < 4; i++) {
				words[2 * i] = ppu.Layers[i].HScroll;
				words[2 * i + 1] = ppu.Layers[i].VScroll;
				words[8 + i] = (uint16_t)ppu.Mode7.Matrix[i];
			}
			words[12] = (uint16_t)ppu.Mode7.HScroll;
			words[13] = (uint16_t)ppu.Mode7.VScroll;
			words[14] = (uint16_t)ppu.Mode7.CenterX;
			words[15] = (uint16_t)ppu.Mode7.CenterY;
			words[16] = ppu.FixedColor;
			out.write((const char*)words, sizeof(words));
		}
		for(const Snap& s : _s.snaps) {
			if(_frame >= s.first && _frame <= s.last && (_frame - s.first) % s.step == 0) {
				_snap.write((const char*)&_frame, 4);
				Append(_snap, MemoryType::SnesWorkRam, 0x2000);
				Append(_snap, MemoryType::Sa1InternalRam, 0x800);
				Append(_snap, MemoryType::SnesSaveRam, 0x2000);
				break;
			}
		}
		if(_frame >= _s.end) {
			_done = true;
			_emu.HdTrace = nullptr;
			finished.Signal();
			return;
		}
		_frame++;
		for(auto [it, last] = _s.pokes.equal_range(_frame); it != last; ++it) {
			if(!it->second.guard || Ram(it->second.guard) == it->second.expected) { Ram(it->second.addr) = it->second.value; }
		}
	}

public:
	AutoResetEvent finished;

	Tracer(Emulator& emu, const Scenario& s, const string& dir) : _emu(emu), _s(s), _dir(dir)
	{
		if(s.sound) { _sound.open(dir + "/sound.bin", ios::binary); _samples.open(dir + "/samples.bin", ios::binary); }
		if(!s.pictures.empty()) { _pictures.open(dir + "/pictures.bin", ios::binary); }
		if(!s.snaps.empty()) { _snap.open(dir + "/snap.bin", ios::binary); _nmi.open(dir + "/interruptions.bin", ios::binary); }
	}

	// sound.bin : cycle u40, adresse u16, valeur u8. Le bit 39 du cycle marque une lecture. Toutes les écritures en mémoire, piles et
	// variables du pilote ($0000-$07FF) exceptées, et les registres $F0-$FF ; parmi les lectures, celles du minuteur et du DSP.
	void Sound(uint64_t clock, uint16_t addr, uint8_t value, bool write) override
	{
		bool reg = addr >= 0xF0 && addr <= 0xFF;
		if(!_sound.is_open() || (write ? !reg && addr < 0x0800 : addr != 0xFD && addr != 0xF3)) { return; }
		uint64_t record = (clock | (uint64_t)!write << 39) | (uint64_t)addr << 40 | (uint64_t)value << 56;
		_sound.write((const char*)&record, 8);
	}

	void Samples(const int16_t* samples, uint32_t count) override
	{
		if(_samples.is_open()) { _samples.write((const char*)samples, count * 2); }
	}

	void Instruction(CpuType type) override
	{
		int id = Index(type);
		Cpu& c = _cpu[id];
		if(!c.state || _s.fast) { return; }
		uint32_t pc = c.state->K << 16 | c.state->PC;
		uint64_t now = Clock(id);
		if(c.count[c.pc]) { c.cycles[c.pc] += now - c.start; }
		if(c.flow) { _edges.Add((uint64_t)(id + 1) << 60 | (uint64_t)c.pc << 24 | pc); }
		c.pc = pc;
		c.start = now;
		c.flow = false;
		c.count[pc]++;
		c.modes[pc] |= 1 << ((c.state->PS >> 4 & 3) | (c.state->EmulationMode ? 4 : 0));
	}

	void Interrupt(CpuType type, uint32_t from, uint32_t to, bool nmi) override
	{
		int id = Index(type);
		(void)from;
		_cpu[id].flow = false;
		if(nmi && !id && _nmi.is_open()) {
			uint32_t record[2] = { _frame, (uint32_t)(Ram(0x7E0062) | Ram(0x7E0063) << 8 | Ram(0x7E003E) << 16) };
			_nmi.write((const char*)record, sizeof(record));
		}
		if(!_s.fast) { _edges.Add((uint64_t)(id + 1) << 60 | (uint64_t)(nmi ? 2 : 1) << 56 | to); }
	}

	void Read(CpuType type, uint32_t addr, uint8_t value, MemoryOperationType op) override
	{
		int id = Index(type);
		Cpu& c = _cpu[id];
		if(!c.state || _s.fast) { return; }
		if(op == MemoryOperationType::ExecOpCode) {
			if(addr == c.pc) { c.flow = IsFlow(value); }
			return;
		}
		if(op != MemoryOperationType::Read) { return; }
		uint32_t to = Canonical(id, addr, BwPage(id));
		if(IsRom(to)) {
			uint32_t offset = to >= 0xC00000 ? to - 0xC00000 : ((to & 0x3F0000) >> 1 | (to & 0x7FFF)) + ((to & 0x800000) ? 0x200000 : 0);
			uint32_t& reader = _romReaders[offset & 0x7FFFFF];
			if(!reader) { reader = c.pc | (id + 1) << 24; }
			return;
		}
		_access.Add((uint64_t)(id + 1) << 60 | (uint64_t)c.pc << 24 | to);
	}

	void Write(CpuType type, uint32_t addr, uint8_t value, MemoryOperationType op) override
	{
		int id = Index(type);
		Cpu& c = _cpu[id];
		if(!c.state || op != MemoryOperationType::Write) { return; }
		uint32_t to = Canonical(id, addr, BwPage(id));
		if(!_s.fast) { _access.Add((uint64_t)(id + 1) << 60 | (uint64_t)1 << 56 | (uint64_t)c.pc << 24 | to); }
		if(to >= 0x2100 && to < 0x4400 && (to < 0x3000 || to >= 0x4000)) {
			if(!id && to == 0x420B) { LogDma(value, false); }
			if(!id && to == 0x420C && value != _regs[to]) { LogDma(value, true); }
			_regs[to] = value;
		}
		for(const Range& w : _s.watches) {
			if(to >= w.first && to <= w.last) {
				uint16_t line = (uint16_t)(_console->GetMemoryManager()->GetMasterClock() / 1364 % 262);
				_watch.push_back({ _console->GetMemoryManager()->GetMasterClock(), _frame, c.pc, to, (uint8_t)id, value, line });
				break;
			}
		}
	}

	bool SetInput(BaseControlDevice* device) override
	{
		if(device->GetPort() > 1) { return false; }
		const vector<uint16_t>& pad = _s.pads[device->GetPort()];
		uint16_t mask = _frame < pad.size() ? pad[_frame] : 0;
		for(int i = 0; i < 12; i++) { device->SetBitValue(i, mask >> i & 1); }
		return true;
	}

	void ProcessNotification(ConsoleNotificationType type, void*) override
	{
		if(type == ConsoleNotificationType::GameLoaded) {
			_console = dynamic_cast<SnesConsole*>(_emu.GetConsoleUnsafe());
			if(_console && _emu.GetRomInfo().Format == RomFormat::Spc) { _emu.HdTrace = nullptr; return; }
			if(!_console || !_console->GetCartridge()->GetSa1()) { Fail("ce n'est pas une cartouche SA-1"); }
			_cpu[0].state = &_console->GetCpu()->GetState();
			_cpu[1].state = &_console->GetCartridge()->GetSa1()->GetCpuState();
			_emu.RegisterInputProvider(this);
		} else if(type == ConsoleNotificationType::PpuFrameDone) {
			EndOfFrame();
		}
	}

	void Save()
	{
		// exec.bin : cpu u8, modes u8, réservé u16, adresse u32, exécutions u32, réservé u32, cycles u64.
		std::ofstream exec(_dir + "/exec.bin", ios::binary);
		for(int id = 0; id < 2; id++) {
			for(uint32_t pc = 0; pc < 1 << 24; pc++) {
				if(_cpu[id].count[pc]) {
					struct { uint8_t cpu, modes; uint16_t pad; uint32_t pc, count, pad2; uint64_t cycles; } r =
						{ (uint8_t)id, _cpu[id].modes[pc], 0, pc, _cpu[id].count[pc], 0, _cpu[id].cycles[pc] };
					exec.write((const char*)&r, sizeof(r));
				}
			}
		}
		// edges.bin : clé = cpu+1 (bits 60-63), interruption 1 IRQ 2 NMI (56-59), origine (24-47), destination (0-23).
		_edges.Write(_dir + "/edges.bin");
		// access.bin : clé = cpu+1 (60-63), 1 si écriture (56-59), instruction (24-47), adresse canonique (0-23).
		_access.Write(_dir + "/access.bin");
		std::ofstream rom(_dir + "/rom_reads.bin", ios::binary);
		rom.write((const char*)_romReaders.data(), 0x400000 * 4);
		std::ofstream watch(_dir + "/watch.bin", ios::binary);
		watch.write((const char*)_watch.data(), _watch.size() * sizeof(WatchRecord));
		std::ofstream dma(_dir + "/dma.bin", ios::binary);
		dma.write((const char*)_dma.data(), _dma.size() * sizeof(DmaRecord));
	}
};

} // namespace

int main(int argc, char** argv)
{
	if(argc != 4) {
		std::cerr << "usage : hd_trace ROM SCÉNARIO DOSSIER" << std::endl;
		return 2;
	}
	Scenario scenario = ParseScenario(argv[2]);
	string dir = argv[3];
	FolderUtilities::SetHomeFolder(dir + "/mesen");

	Emulator emu;
	emu.Initialize(false);
	EmuSettings* settings = emu.GetSettings();
	settings->GetSnesConfig().Port1.Type = ControllerType::SnesController;
	settings->GetSnesConfig().Port2.Type = ControllerType::SnesController;
	settings->GetSnesConfig().RamPowerOnState = scenario.ram;
	settings->GetSnesConfig().DisableFrameSkipping = true;
	settings->GetPreferences().RewindBufferSize = 0;
	settings->GetPreferences().AutoSaveStateDelay = 0;
	settings->GetEmulationConfig().EmulationSpeed = 0; // vitesse maximale

	settings->GetAudioConfig().SampleRate = AudioRate;
	settings->GetAudioConfig().DisableDynamicSampleRate = true;
	AudioCapture audio;
	if(scenario.audio) { emu.GetSoundMixer()->RegisterAudioDevice(&audio); }

	auto tracer = std::make_shared<Tracer>(emu, scenario, dir);
	emu.GetNotificationManager()->RegisterNotificationListener(tracer);
	emu.HdTrace = tracer.get();
	if(!emu.LoadRom(VirtualFile(argv[1]), VirtualFile(""))) { Fail("ROM refusée par Mesen"); }
	tracer->finished.Wait();
	emu.Stop(false, true, false);
	if(scenario.audio) {
		emu.GetSoundMixer()->RegisterAudioDevice(nullptr);
		audio.Write(dir + "/audio.wav");
	}
	tracer->Save();
	emu.Release();
	return 0;
}
