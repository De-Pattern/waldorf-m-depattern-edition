/* Arithmetic of 1.11 in less flash: pow and the complex functions of the C library had one user each. */
#include "dsp_link.h"
#include "small_math.h"
#include "system.h"

static const double NOTE_0 = 0.018581361171917516;	/* 2^(-69/12): note 0 from the tuning pitch, note 69 */
static const double SEMITONE = 1.0594630943592953;	/* 2^(1/12) */

/* The frequency of each note in equal temperament, at the master tune of the settings. */
void note_frequencies_fill()
{
	double hz = ss_master_tune.master_tune * NOTE_0;

	for (float &note : note_frequency) {
		note = static_cast<float>(hz);
		hz *= SEMITONE;
	}
}

#ifdef WM_PATCH
/* Complex product and quotient of the filter curve: (s0 + i s1) and (s2 + i s3) to s0 + i s1. The arguments of the
   curve are finite, so the cases of the library for infinity and NaN are left out. */
void complex_product() LABEL(__mulsc3);
__attribute__((naked)) void complex_product()
{
	__asm__(".fpu fpv4-sp-d16\n\t"
		"vmul.f32 s13, s0, s2\n\t"
		"vmul.f32 s12, s1, s3\n\t"
		"vmul.f32 s11, s0, s3\n\t"
		"vmul.f32 s10, s2, s1\n\t"
		"vsub.f32 s0, s13, s12\n\t"
		"vadd.f32 s1, s11, s10\n\t"
		"bx lr");
}

/* By the larger part of the divisor, so that nothing overflows (Smith). Swapping the parts of both numbers turns the
   sign of the second part of the result. */
void complex_quotient() LABEL(__divsc3);
__attribute__((naked)) void complex_quotient()
{
	__asm__(".fpu fpv4-sp-d16\n\t"
		"vabs.f32 s14, s2\n\t"
		"vabs.f32 s15, s3\n\t"
		"vcmpe.f32 s14, s15\n\t"
		"vmrs APSR_nzcv, fpscr\n\t"
		"itttt mi\n\t"
		"vmovmi.f32 s14, s0\n\t"
		"vmovmi.f32 s0, s1\n\t"
		"vmovmi.f32 s1, s14\n\t"
		"vmovmi.f32 s14, s2\n\t"
		"itt mi\n\t"
		"vmovmi.f32 s2, s3\n\t"
		"vmovmi.f32 s3, s14\n\t"
		"vdiv.f32 s15, s3, s2\n\t"
		"vfma.f32 s2, s3, s15\n\t"
		"vmov.f32 s14, s0\n\t"
		"vfma.f32 s14, s1, s15\n\t"
		"vfms.f32 s1, s0, s15\n\t"
		"vdiv.f32 s0, s14, s2\n\t"
		"vdiv.f32 s1, s1, s2\n\t"
		"it mi\n\t"
		"vnegmi.f32 s1, s1\n\t"
		"bx lr");
}
#endif
