/*=============================================================================
	Port3240_Speex.h: the Speex 1.0.4 codec as statically linked into the Huxley 3240 exe (HuxleyMMOGame.exe,
	version string "speex-1.0.4" at 0x1235A578), reverse-ported from the exe for the GameSpy voice SDK
	(Port3240_GV*.cpp). Only the narrowband and wideband modes are in the exe's reachable set (the GameSpy
	glue 0x10921B80 selects speex_nb_mode 0x1235A1C0 or speex_wb_mode 0x1235A3F4); ultra-wideband is not ported.

	Everything lives in namespace HuxSpeex so the names cannot collide with the engine.
	Structure layouts follow the exe's offsets (noted per member) so the code reads like the disassembly.
=============================================================================*/

#ifndef _PORT3240_SPEEX_H
#define _PORT3240_SPEEX_H

#include <math.h>
#include <string.h>
#include <stdlib.h>
#include <stdio.h>

namespace HuxSpeex
{

#define SPX_M_PI 3.14159265358979323846

/** exe stack_alloc.h PUSH(): align the scratch stack to 4 bytes, then reserve size*sizeof(type) */
#define SPX_ALIGN(stack)			((stack) += ((4 - (int)(size_t)(stack)) & 3))
#define SPX_PUSH(stack, size, type)	(SPX_ALIGN(stack), ((stack) += (size)*sizeof(type)), (type*)((stack)-(size)*sizeof(type)))

/* Encoder/decoder requests (speex.h 1.0.4) */
#define SPEEX_SET_ENH					0
#define SPEEX_GET_ENH					1
#define SPEEX_GET_FRAME_SIZE			3
#define SPEEX_SET_QUALITY				4
#define SPEEX_SET_MODE					6
#define SPEEX_GET_MODE					7
#define SPEEX_SET_LOW_MODE				8
#define SPEEX_GET_LOW_MODE				9
#define SPEEX_SET_HIGH_MODE				10
#define SPEEX_GET_HIGH_MODE				11
#define SPEEX_SET_VBR					12
#define SPEEX_GET_VBR					13
#define SPEEX_SET_VBR_QUALITY			14
#define SPEEX_GET_VBR_QUALITY			15
#define SPEEX_SET_COMPLEXITY			16
#define SPEEX_GET_COMPLEXITY			17
#define SPEEX_SET_BITRATE				18
#define SPEEX_GET_BITRATE				19
#define SPEEX_SET_HANDLER				20
#define SPEEX_SET_USER_HANDLER			22
#define SPEEX_SET_SAMPLING_RATE			24
#define SPEEX_GET_SAMPLING_RATE			25
#define SPEEX_RESET_STATE				26
#define SPEEX_GET_RELATIVE_QUALITY		29
#define SPEEX_SET_VAD					30
#define SPEEX_GET_VAD					31
#define SPEEX_SET_ABR					32
#define SPEEX_GET_ABR					33
#define SPEEX_SET_DTX					34
#define SPEEX_GET_DTX					35
#define SPEEX_GET_LOOKAHEAD				39
#define SPEEX_GET_PI_GAIN				100
#define SPEEX_GET_EXC					101
#define SPEEX_GET_INNOV					102
#define SPEEX_GET_DTX_STATUS			103

#define SPEEX_MODE_FRAME_SIZE			0
#define SPEEX_SUBMODE_BITS_PER_FRAME	1

#define SPEEX_INBAND_MAX_CALLBACKS		16
#define NB_SUBMODES						16
#define NB_SUBMODE_BITS					4
#define SB_SUBMODES						8
#define SB_SUBMODE_BITS					3

#define VBR_MEMORY_SIZE					5

/*-----------------------------------------------------------------------------
	bits.c
-----------------------------------------------------------------------------*/

/** 36 bytes (the GameSpy glue keeps one at 0x1239A6B4) */
struct SpeexBits
{
	char *bytes;		// +0
	int   nbBits;		// +4
	int   bytePtr;		// +8
	int   bitPtr;		// +12
	int   owner;		// +16
	int   overflow;		// +20
	int   buf_size;		// +24
	int   reserved1;	// +28
	void *reserved2;	// +32
};

void speex_bits_init(SpeexBits *bits);
void speex_bits_destroy(SpeexBits *bits);
void speex_bits_reset(SpeexBits *bits);
void speex_bits_read_from(SpeexBits *bits, char *bytes, int len);
void speex_bits_flush(SpeexBits *bits);
int  speex_bits_write(SpeexBits *bits, char *bytes, int max_len);
void speex_bits_pack(SpeexBits *bits, int data, int nbBits);

unsigned int speex_bits_unpack_unsigned(SpeexBits *bits, int nbBits);
unsigned int speex_bits_peek(SpeexBits *bits);
void speex_bits_advance(SpeexBits *bits, int n);
int  speex_bits_remaining(SpeexBits *bits);
void speex_bits_insert_terminator(SpeexBits *bits);

/*-----------------------------------------------------------------------------
	modes.h
-----------------------------------------------------------------------------*/

struct SpeexMode;

typedef void *(*encoder_init_func)(const SpeexMode *mode);
typedef void (*encoder_destroy_func)(void *st);
typedef int (*encode_func)(void *state, float *in, SpeexBits *bits);
typedef int (*encoder_ctl_func)(void *state, int request, void *ptr);
typedef void *(*decoder_init_func)(const SpeexMode *mode);
typedef void (*decoder_destroy_func)(void *st);
typedef int (*decode_func)(void *state, SpeexBits *bits, float *out);
typedef int (*decoder_ctl_func)(void *state, int request, void *ptr);
typedef int (*mode_query_func)(const void *mode, int request, void *ptr);

/** 52 bytes */
struct SpeexMode
{
	const void *mode;					// +0
	mode_query_func query;				// +4
	const char *modeName;				// +8
	int modeID;							// +12
	int bitstream_version;				// +16
	encoder_init_func enc_init;			// +20
	encoder_destroy_func enc_destroy;	// +24
	encode_func enc;					// +28
	decoder_init_func dec_init;			// +32
	decoder_destroy_func dec_destroy;	// +36
	decode_func dec;					// +40
	encoder_ctl_func enc_ctl;			// +44
	decoder_ctl_func dec_ctl;			// +48
};

typedef void (*lsp_quant_func)(float *, float *, int, SpeexBits *);
typedef void (*lsp_unquant_func)(float *, int, SpeexBits *);
typedef int (*ltp_quant_func)(float *, float *, float *, float *, float *, float *, const void *, int, int, float,
							   int, int, SpeexBits *, char *, float *, float *, int);
typedef void (*ltp_unquant_func)(float *, int, int, float, const void *, int, int *, float *, SpeexBits *, char *, int,
								  int, float);
typedef void (*innovation_quant_func)(float *, float *, float *, float *, const void *, int, int, float *, float *,
									   SpeexBits *, char *, int);
typedef void (*innovation_unquant_func)(float *, const void *, int, SpeexBits *, char *);

/** 64 bytes */
struct SpeexSubmode
{
	int lbr_pitch;							// +0
	int forced_pitch_gain;					// +4
	int have_subframe_gain;					// +8
	int double_codebook;					// +12
	lsp_quant_func lsp_quant;				// +16
	lsp_unquant_func lsp_unquant;			// +20
	ltp_quant_func ltp_quant;				// +24
	ltp_unquant_func ltp_unquant;			// +28
	const void *ltp_params;					// +32
	innovation_quant_func innovation_quant;	// +36
	innovation_unquant_func innovation_unquant;	// +40
	const void *innovation_params;			// +44
	float lpc_enh_k1;						// +48
	float lpc_enh_k2;						// +52
	float comb_gain;						// +56
	int bits_per_frame;						// +60
};

/** 156 bytes */
struct SpeexNBMode
{
	int frameSize;		// +0
	int subframeSize;	// +4
	int lpcSize;		// +8
	int bufSize;		// +12
	int pitchStart;		// +16
	int pitchEnd;		// +20
	float gamma1;		// +24
	float gamma2;		// +28
	float lag_factor;	// +32
	float lpc_floor;	// +36
	float preemph;		// +40
	const SpeexSubmode *submodes[NB_SUBMODES];	// +44
	int defaultSubmode;	// +108
	int quality_map[11];// +112
};

/** 176 bytes */
struct SpeexSBMode
{
	const SpeexMode *nb_mode;	// +0
	int frameSize;		// +4
	int subframeSize;	// +8
	int lpcSize;		// +12
	int bufSize;		// +16
	float gamma1;		// +20
	float gamma2;		// +24
	float lag_factor;	// +28
	float lpc_floor;	// +32
	float preemph;		// +36
	float folding_gain;	// +40
	const SpeexSubmode *submodes[SB_SUBMODES];	// +44
	int defaultSubmode;	// +76
	int low_quality_map[11];	// +80
	int quality_map[11];		// +124
	const float (*vbr_thresh)[11];	// +168
	int nb_modes;		// +172
};

/** ltp.h */
struct ltp_params
{
	const signed char *gain_cdbk;
	int gain_bits;
	int pitch_bits;
};

/** cb_search.h */
struct split_cb_params
{
	int subvect_size;
	int nb_subvect;
	const signed char *shape_cb;
	int shape_bits;
	int have_sign;
};

extern const SpeexMode speex_nb_mode;	// exe 0x1235A1C0
extern const SpeexMode speex_wb_mode;	// exe 0x1235A3F4

int speex_mode_query(const SpeexMode *mode, int request, void *ptr);

/*-----------------------------------------------------------------------------
	speex.c / speex_callbacks.h
-----------------------------------------------------------------------------*/

typedef int (*speex_callback_func)(SpeexBits *bits, void *state, void *data);

/** 20 bytes */
struct SpeexCallback
{
	int callback_id;
	speex_callback_func func;
	void *data;
	void *reserved1;
	int reserved2;
};

void *speex_encoder_init(const SpeexMode *mode);
void speex_encoder_destroy(void *state);
int speex_encode(void *state, float *in, SpeexBits *bits);
void *speex_decoder_init(const SpeexMode *mode);
void speex_decoder_destroy(void *state);
int speex_decode(void *state, SpeexBits *bits, float *out);
int speex_encoder_ctl(void *state, int request, void *ptr);
int speex_decoder_ctl(void *state, int request, void *ptr);

int speex_inband_handler(SpeexBits *bits, SpeexCallback *callback_list, void *state);
int speex_default_user_handler(SpeexBits *bits, void *state, void *data);

/*-----------------------------------------------------------------------------
	misc.c
-----------------------------------------------------------------------------*/

void *speex_alloc(int size);
void *speex_realloc(void *ptr, int size);
void speex_free(void *ptr);
void *speex_move(void *dest, void *src, int n);
void speex_error(const char *str);
void speex_warning(const char *str);
void speex_warning_int(const char *str, int val);
void speex_rand_vec(float std, float *data, int len);
float speex_rand(float std);

/*-----------------------------------------------------------------------------
	filters.c, lpc.c, lsp.c, quant_lsp.c, vq.c, ltp.c, cb_search.c, vbr.c
-----------------------------------------------------------------------------*/

struct CombFilterMem
{
	int last_pitch;
	float last_pitch_gain[3];
	float smooth_gain;
};

void bw_lpc(float gamma, const float *lpc_in, float *lpc_out, int order);
void filter_mem2(const float *x, const float *num, const float *den, float *y, int N, int ord, float *mem);
void iir_mem2(const float *x, const float *den, float *y, int N, int ord, float *mem);
void fir_mem2(const float *x, const float *num, float *y, int N, int ord, float *mem);
void syn_percep_zero(const float *x, const float *ak, const float *awk1, const float *awk2, float *y, int N, int ord, char *stack);
void residue_percep_zero(const float *xx, const float *ak, const float *awk1, const float *awk2, float *y, int N, int ord, char *stack);
void qmf_decomp(const float *xx, const float *aa, float *y1, float *y2, int N, int M, float *mem, char *stack);
void fir_mem_up(const float *x, const float *a, float *y, int N, int M, float *mem, char *stack);
void comb_filter_mem_init(CombFilterMem *mem);
void comb_filter(float *exc, float *new_exc, float *ak, int p, int nsf, int pitch, float *pitch_gain, float comb_gain, CombFilterMem *mem);

float wld(float *lpc, const float *ac, float *ref, int p);
void _spx_autocorr(const float *x, float *ac, int lag, int n);

int lpc_to_lsp(float *a, int lpcrdr, float *freq, int nb, float delta, char *stack);
void lsp_to_lpc(float *freq, float *ak, int lpcrdr, char *stack);
void lsp_enforce_margin(float *lsp, int len, float margin);

void lsp_quant_nb(float *lsp, float *qlsp, int order, SpeexBits *bits);
void lsp_unquant_nb(float *lsp, int order, SpeexBits *bits);
void lsp_quant_lbr(float *lsp, float *qlsp, int order, SpeexBits *bits);
void lsp_unquant_lbr(float *lsp, int order, SpeexBits *bits);
void lsp_quant_high(float *lsp, float *qlsp, int order, SpeexBits *bits);
void lsp_unquant_high(float *lsp, int order, SpeexBits *bits);

int vq_index(float *in, const float *codebook, int len, int entries);
void vq_nbest(float *in, const float *codebook, int len, int entries, float *E, int N, int *nbest, float *best_dist);
void vq_nbest_sign(float *in, const float *codebook, int len, int entries, float *E, int N, int *nbest, float *best_dist);

void open_loop_nbest_pitch(float *sw, int start, int end, int len, int *pitch, float *gain, int N, char *stack);
int pitch_search_3tap(float *target, float *sw, float *ak, float *awk1, float *awk2, float *exc, const void *par,
					  int start, int end, float pitch_coef, int p, int nsf, SpeexBits *bits, char *stack, float *exc2,
					  float *r, int complexity);
void pitch_unquant_3tap(float *exc, int start, int end, float pitch_coef, const void *par, int nsf, int *pitch_val,
						float *gain_val, SpeexBits *bits, char *stack, int count_lost, int subframe_offset,
						float last_pitch_gain);
int forced_pitch_quant(float *target, float *sw, float *ak, float *awk1, float *awk2, float *exc, const void *par,
					   int start, int end, float pitch_coef, int p, int nsf, SpeexBits *bits, char *stack,
					   float *exc2, float *r, int complexity);
void forced_pitch_unquant(float *exc, int start, int end, float pitch_coef, const void *par, int nsf, int *pitch_val,
						  float *gain_val, SpeexBits *bits, char *stack, int count_lost, int subframe_offset,
						  float last_pitch_gain);

void split_cb_search_shape_sign(float *target, float *ak, float *awk1, float *awk2, const void *par, int p, int nsf,
								float *exc, float *r, SpeexBits *bits, char *stack, int complexity);
void split_cb_shape_sign_unquant(float *exc, const void *par, int nsf, SpeexBits *bits, char *stack);
void noise_codebook_quant(float *target, float *ak, float *awk1, float *awk2, const void *par, int p, int nsf,
						  float *exc, float *r, SpeexBits *bits, char *stack, int complexity);
void noise_codebook_unquant(float *exc, const void *par, int nsf, SpeexBits *bits, char *stack);

/** 64 bytes */
struct VBRState
{
	float energy_alpha;					// +0
	float average_energy;				// +4
	float last_energy;					// +8
	float last_log_energy[VBR_MEMORY_SIZE];	// +12
	float accum_sum;					// +32
	float last_pitch_coef;				// +36
	float soft_pitch;					// +40
	float last_quality;					// +44
	float noise_level;					// +48
	float noise_accum;					// +52
	float noise_accum_count;			// +56
	int   consec_noise;					// +60
};

void vbr_init(VBRState *vbr);
float vbr_analysis(VBRState *vbr, float *sig, int len, int pitch, float pitch_coef);
void vbr_destroy(VBRState *vbr);

/*-----------------------------------------------------------------------------
	Tables (Port3240_SpeexTables.cpp, values copied from the exe's .data)
-----------------------------------------------------------------------------*/

extern const signed char cdbk_nb[];			// 0x1235C280 64x10
extern const signed char cdbk_nb_low1[];	// 0x1235C500 64x5
extern const signed char cdbk_nb_low2[];	// 0x1235C640 64x5
extern const signed char cdbk_nb_high1[];	// 0x1235C780 64x5
extern const signed char cdbk_nb_high2[];	// 0x1235C8C0 64x5
extern const signed char high_lsp_cdbk[];	// 0x1235CA00 64x8
extern const signed char high_lsp_cdbk2[];	// 0x1235CC00 64x8
extern const float vbr_nb_thresh[9][11];
extern const float vbr_hb_thresh[5][11];

/*-----------------------------------------------------------------------------
	nb_celp.c / sb_celp.c
-----------------------------------------------------------------------------*/

void *nb_encoder_init(const SpeexMode *m);
void nb_encoder_destroy(void *state);
int nb_encode(void *state, float *in, SpeexBits *bits);
void *nb_decoder_init(const SpeexMode *m);
void nb_decoder_destroy(void *state);
int nb_decode(void *state, SpeexBits *bits, float *out);
int nb_encoder_ctl(void *state, int request, void *ptr);
int nb_decoder_ctl(void *state, int request, void *ptr);
int nb_mode_query(const void *mode, int request, void *ptr);

void *sb_encoder_init(const SpeexMode *m);
void sb_encoder_destroy(void *state);
int sb_encode(void *state, float *in, SpeexBits *bits);
void *sb_decoder_init(const SpeexMode *m);
void sb_decoder_destroy(void *state);
int sb_decode(void *state, SpeexBits *bits, float *out);
int sb_encoder_ctl(void *state, int request, void *ptr);
int sb_decoder_ctl(void *state, int request, void *ptr);
int wb_mode_query(const void *mode, int request, void *ptr);

}	// namespace HuxSpeex

#endif	//#ifndef _PORT3240_SPEEX_H
