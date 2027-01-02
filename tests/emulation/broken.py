"""Does the gate notice? Builds the firmware with one fault at a time in a copy of the tree, and runs the check that has to fail.
Result: broken.txt. A fault that passes is a hole in the gate."""
import sys,os,re,shutil,subprocess
B='/home/claude/mm';M='/home/claude/m';P=M+'/tc/xpacks/.bin/arm-none-eabi-'
F=[ # what is broken, file, old, new, checks that have to fail
('decay of the amplifier 0.001 % faster','src/dsp/decay_rate.cpp','	env->coef_decay = factor;','	env->coef_decay = factor * 0.99999f;',['bit60']),
('VocKeys with four more bands','src/dsp/vocoder.h','BANDS = 12','BANDS = 16',['cost']),
('a wait of 3000 loops in every effect block','src/dsp/effects.cpp','	ram.held_peak = peak;\n','	ram.held_peak = peak;\n	for (int i = 0; i < 3000; i++)\n		__asm__ volatile("nop");\n',['load','cost']),
('the limiter comes a block late, VocKeys too loud','src/dsp/vocoder.cpp','SIDES = 1.3f','SIDES = 9.0f',['sound']),
('levels of the VocKeys bands tremble','src/dsp/vocoder.cpp','MEAN = 0.15f, RISE = 0.35f','MEAN = 1, RISE = 1',['steady']),
('Hall forgets to wrap its ring','src/dsp/tank.cpp','		if (write >= size)\n			write -= size;\n		const float d','		const float d',['fuzz']),
('an interrupt of the DSP that never returns','src/dsp/host_link.cpp','	const uint8_t head = host_msg_ring[HOST_MSG_RING_HEAD], next = head + 1;\n','	const uint8_t head = host_msg_ring[HOST_MSG_RING_HEAD], next = head + 1;\n	((void (*)())0x30000001)();\n',['link']),
('the DSP jumps to nowhere at its start','src/dsp/start.cpp','	host_link_init();\n','	host_link_init();\n	((void (*)())0x30000001)();\n',['dspboot']),
('the DSP hangs at its start','src/dsp/start.cpp','	host_link_init();\n','	host_link_init();\n	for (;;)\n		__asm__ volatile("nop");\n',['dspboot']),
('the host takes a transfer with a wrong checksum','src/host_update.cpp','STAGE_BASE), length) == crc;','STAGE_BASE), length) != crc + 1;',['update']),
('the copier starts one page early, in the boot loader','src/host_update.cpp','"1:	sub	r4, r0, #COPIER_FLASH_BASE\\n"\n','"1:	sub	r4, r0, #COPIER_FLASH_BASE\\n"\n	"	sub	r4, r4, #2048\\n"\n',['update']),
('the first sector of a DSP is written first, not last','src/dsp_loader.cpp','	if (work.last)\n		sector_program(0);\n','	sector_program(0);\n',['install']),
('the DSP loader leaves out the last word of a block','src/dsp_loader.cpp','for (unsigned i = LOADER_BLOCK_WORDS; i-- != 0;)\n			if','for (unsigned i = LOADER_BLOCK_WORDS - 1; i-- != 0;)\n			if',['install']),        # shows as an installation that never ends

('the host writes into its own program flash','src/start.cpp','	post_system_event(code, value, type);','	*reinterpret_cast<volatile uint32_t *>(0x08030000) = value;\n	post_system_event(code, value, type);',['flash']),
('the host crashes at its start','src/start.cpp','	memset(feature_ram_start, 0, feature_ram_end - feature_ram_start);\n','	memset(feature_ram_start, 0, feature_ram_end - feature_ram_start);\n	*reinterpret_cast<volatile uint32_t *>(0x70000000) = 1;\n',['updown','recall']),
('an old Vocoder sound keeps its pitch','src/effect_slot.cpp','		v[EFFECT_TIME] = EFFECT_CENTRE;\n','',['fields','sysex']),
('MAX is missing on the source dials','src/shape_page.cpp','return place == 1 ? static_cast<int>(MOD_SOURCE_MAX)','return place == 1 ? 1',['host']),
('a shadow one pixel too far','src/lcd_frame.cpp','SHADOW_NEAR = 2','SHADOW_NEAR = 3',['maroon']),
('curves of Tallent sounds are not limited','src/sysex_in.cpp','return curve < -64 ? -64 : curve > 127 ? 127 : curve;','return curve < -64 ? -64 : curve > 100 ? 100 : curve;',['sysex']),
('the DSP takes a damaged batch','src/dsp/host_link.cpp','	if (block_check(block.sum) != check)\n','	if (false)\n',['link']),
('the same, for a single sound','src/dsp/decay_rate.cpp','	env->coef_decay = factor;','	env->coef_decay = factor * 0.999f;',['bit']),
('a curve that goes over its end','src/dsp/shape.cpp','return x <= 0 ? 0 : x >= 1 ? 1 : x / (x + (1 - x) * k);','return x <= 0 ? 0 : x >= 1 ? 1 : 1.2f * x / (x + (1 - x) * k);',['envelopes']),
('a fault in the interrupt of the link','src/dsp/host_link.cpp','	if (block.pieces == 0) {\n		host_msg_word','	if (block.pieces == 0) {\n		*reinterpret_cast<volatile uint32_t *>(0xC0000000) = 1;\n		host_msg_word',['dsprun']),
('the effect picture writes to nowhere','src/effect_picture.cpp','			const int shift = effect[EFFECT_FEEDBACK] - EFFECT_CENTRE,','			*reinterpret_cast<volatile uint32_t *>(0x70000000) = 1;\n			const int shift = effect[EFFECT_FEEDBACK] - EFFECT_CENTRE,',['effectpage']),
('a wrong colour table stops the screen','src/lcd_frame.cpp','	if (display_color == DISPLAY_BLUE ||','	if (display_color == DISPLAY_BLUE)\n		*reinterpret_cast<volatile uint32_t *>(0x70000000) = 1;\n	if (display_color == DISPLAY_BLUE ||',['colour0']),
('NaN in the state of Hall','src/dsp/effects.cpp','	ram.held_peak = peak;\n','	static int age;\n	if (++age == 300)\n		reinterpret_cast<volatile uint32_t *>(&ram.shared)[40] = 0x7fc00000;\n	ram.held_peak = peak;\n',['fuzz']),
('the copier erases only the first page','src/host_update.cpp','	"	bhi	1b\\n"','	"	bhi	2b\\n"',['update']),
('the running firmware erases a page of itself','src/start.cpp','	post_system_event(code, value, type);','	*reinterpret_cast<volatile uint32_t *>(0x40022008) = 0x45670123;\n	*reinterpret_cast<volatile uint32_t *>(0x40022014) = 2 | 100 << 3 | 1 << 16;\n	post_system_event(code, value, type);',['flash']),
('the settings of one effect stay in the next','src/effect_page.cpp','		if (to == 0)\n			continue;','		if (to == 0 || i < 3)\n			continue;',['effects']),
('a knob without a picture','src/effect_picture.cpp','32 + effect[EFFECT_DAMPING] * 3 / 4','KNOB_ONE',['effects']),
('the picture is not drawn again','src/effect_page.cpp','		if (is_effect_param(param))\n			view->drawn = 0;','		if (param == SP_EFFECT)\n			view->drawn = 0;',['effects']),
('another sound finds the old settings','src/effect_slot.cpp','	if (first == 0)\n		effect_settings_forget();\n','',['sysex']),
('a new display colour is not stored','src/main_loop.cpp','	display_color_keep();\n','',['power']),
('the display colour is stored again and again','src/panel_settings.cpp','if ((display_color != stored[0] || screen_follows != stored[1]) && standby_quiet())','if (standby_quiet())',['power']),
('Mask without its smooth edges','src/dsp/warp_modern.cpp','	if (!flips)\n		return;','	if (flips || !flips)\n		return;',['warps']),
('Mask that sets bits and does not flip them','src/dsp/warp_kernels.h','p[0] ^ flips, p[1] ^ flips','p[0] | flips, p[1] | flips',['warps']),
('PD writes outside its block','src/dsp/warp_modern.cpp','void read_distorted(const Line &l) { ','void read_distorted(const Line &l) { *reinterpret_cast<volatile uint32_t *>(0x70000000) = 1; ',['warps']),
('PD aliases on high notes','src/dsp/warp_kernels.h','	return slope < most ? slope : most > PLAIN ? most : PLAIN;','	return most ? slope : PLAIN;',['warps']),
('the name of a warp is missing','src/warp_page.cpp','"FM Noise\\0" "Mask\\0" "PD\\0"','"FM Noise\\0" "PD\\0" "PD\\0"',['warppage']),
('PD without a picture','src/warp_picture.cpp','		return sine(((phase + ONE / 4) & HALF) + way);','		return plain;',['warppage']),
('the page patches a byte wrong','web/patcher.mjs',"const FORMAT = 'wmpatch 2';","const FORMAT = 'wmpatch 2', copyBytes = Uint8Array.prototype.set;\nUint8Array.prototype.set = function (from, at) { copyBytes.call(this, from, at); if (this.length > 200000 && this.length < 240000) this[5000] = 0x5a; };",['official']),
('Teal without its grain','src/lcd_frame.cpp','		if (!grained_display()) {','		if (!grained_display() || display_color == DISPLAY_TEAL) {',['teal']),
('Teal comes out as Maroon','src/lcd_frame.cpp','	return grain_colors[glowing_display() ? 0 : display_color - DISPLAY_AMBER];','	return grain_colors[glowing_display() ? 0 : 1];',['teal']),
('the pictures are drawn at rest too','src/moving.cpp','	if (state == moving.shown)\n		return false;\n','',['moving']),
('the end of a note does not reach the picture','src/voices.cpp','		picture_note_off(voice);','		(void)voice;',['moving']),
('the pictures move although they are set to Still','src/moving.cpp','|| pictures_still() || ui_task','|| ui_task',['moving']),
('Cloud with one grain only','src/dsp/warp_modern.cpp','SECOND ? out[i] + x : x;','x;',['warps']),
('Trap moves its levels at once','src/dsp/carter.cpp','t.level += (t.aim - before) * GAIN_STEP;','t.level += (t.to - before) * 0.25f;',['ratchet']),
('the glow forgets the row below','src/lcd_frame.cpp','beside = above | below;','beside = above;',['red']),
('the amplifiers of an effect close at volume 0','src/dsp/effects.cpp','		if (voice_vca_scale[voice] * master_gain < 1)','		if (false)',['amps']),
('the samples jump with the amplifier, as in 1.4.0','src/dsp/amp_level.cpp','const float line = before + (amplifier - before) * block / BLOCKS;','const float line = amplifier;',['amps']),
('a knob opens the page beside its own','src/sound_view.cpp','subpage = target % SECTION;','subpage = target % SECTION ^ 1;',['follow']),
('the page follows MIDI too','src/sound_view.cpp','pages_still() || part_state[SEL_SKIP_NEXT_CC] ||','pages_still() ||',['follow']),
('two knobs throw the page back and forth','src/sound_view.cpp','enum { REST_MS = 300,','enum { REST_MS = 1,',['follow']),
('a modulated symmetry goes past the end of the knob','src/dsp/shape.cpp','symmetry = moved > low ? moved < high ? moved : high : low;','symmetry = moved;',['symmetry']),
('LFO 2 takes the modulation of LFO 1','src/dsp/shape.cpp','lfos->shape2, &p[LFO2_SYMMETRY_MOD]','lfos->shape2, &p[LFO1_SYMMETRY_MOD]',['symmetry']),
('a part on another output feeds the effect','src/dsp/effects.cpp',' &&\n		    voice_state[voice].aux_out == voice_state[EFFECT_LEFT_VOICE].aux_out)',')',['aux']),
('the volume moves the samples of the effect twice','src/dsp/amp_level.cpp',' ||\n		    effect_voice(voice))',')',['fxvolume']),
('a tail ends at once','src/dsp/effects.cpp','LEAVE_BLOCKS = 32;','LEAVE_BLOCKS = 1;',['tail']),
('the busy functions lie where the linker likes','tools/make_patch.py','    if not args.first or not path.exists():','    if True:',['cache']),
('an older sound gets what lay behind it as its symmetry','src/effect_slot.cpp','if (stored.rest_check != rest_check_of(stored))','if (false)',['fields']),
('a note waits for the picture','src/moving.cpp','\tmoving.voice = voice + 1;','\tmoving.voice = voice + 1;\n\tfor (const uint32_t t = Milliseconds::now(); Milliseconds::now() - t < 4;)\n\t\t;',['feel']),
('a dial below the display opens the page of another parameter','src/sound_view.cpp','static_cast<uint16_t>(now - moved_at) < REST_MS ||\n\t    (there && at<int>(at<void *>(view, SV_CHILD_PAGE), PAGE_SUBPAGE) == subpage) || page_shows(view, param))','(there && at<int>(at<void *>(view, SV_CHILD_PAGE), PAGE_SUBPAGE) == subpage))',['follow']),
('the samples fall to the bottom at volume 0 again','src/dsp/patch_layout.json','"text": "b.w .+0x60a"','"text": "bne.w .+0x60a"',['amps']),
('a function of 1.11 in the ITCM RAM is forgotten','src/dsp/patch_layout.json','  {"kind": "entry", "address": "0x08009144", "bytes": 8},\n','',['moved']),
('a branch of 1.11 in the ITCM RAM is not sent on','src/dsp/moved_code.cpp','	send(0x08008c18, reinterpret_cast<uint32_t>(in_itcm(0x0800d264)));\n','',['moved']),
('the mark of an LFO is not wiped','src/curve_picture.cpp','	curve_columns(view, first, last, LFO_CENTRE, view->height - 2, rows);\n	lfo_mark(view, to);','	lfo_mark(view, to);',['moving']),
]
def tree():
    shutil.rmtree(B,ignore_errors=True);os.makedirs(B)
    for d in('ref','tc'):os.symlink(f'{M}/{d}',f'{B}/{d}')
    shutil.copytree(M+'/te',B+'/te',symlinks=True,ignore=shutil.ignore_patterns('.git','node_modules','dist'));shutil.copytree(M+'/re',B+'/re',ignore=shutil.ignore_patterns('__pycache__','*.wav','*.png'))
    subprocess.run(['git','init','-q'],cwd=B+'/te')
    for r,_,fs in os.walk(B+'/re'):
        for f in fs:
            if f.endswith(('.py','.sh')):
                p=f'{r}/{f}';s=open(p).read();s2=re.sub(r'/home/claude/m/(te|re)',r'/home/claude/mm/\1',s)
                if s2!=s:open(p,'w').write(s2)
def build():
    r=subprocess.run(['make',f'PREFIX={P}',f'DSP_PREFIX={P}'],cwd=B+'/te',capture_output=True,text=True)
    if r.returncode:return (r.stderr+r.stdout).strip().splitlines()[-1][:150]
    r=subprocess.run([sys.executable,'apply.py','host','dsp'],cwd=B+'/re',capture_output=True,text=True);return r.stderr[-150:] if r.returncode else None
if __name__=='__main__':
    tree() if not os.environ.get('KEEP') else None;only=sys.argv[1:];out=open(M+'/re/broken.txt','a' if only else 'w')
    def say(*a):print(*a,flush=True);print(*a,file=out,flush=True)
    e=build();assert not e,e
    for n,(what,f,a,b,ch) in enumerate(F):
        if only and str(n) not in only or a is None:continue
        p=f'{B}/te/{f}';s=open(p).read();assert s.count(a)==1,(what,s.count(a));open(p,'w').write(s.replace(a,b))
        e=build()
        if e:say(f'{n:2d} STOPPED BY THE BUILD  {what}: {e}')
        else:
            for c in ch:
                r=subprocess.run([sys.executable,'gate.py',c],cwd=B+'/re',capture_output=True,text=True);l=next((x for x in r.stdout.splitlines() if c in x),'?'+r.stderr[-200:])
                say(f'{n:2d} {"CAUGHT" if l.startswith("FAIL") else "HOLE  "} by {c}: {what} | {l[28:150]}')
        open(p,'w').write(s)
