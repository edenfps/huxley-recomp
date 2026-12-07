/*=============================================================================
	Port3240_SpeexSb.cpp: Speex 1.0.4 wideband sub-band CELP (sb_celp.c) as statically linked into the Huxley 3240
	exe, reverse-ported from the exe. This is the codec the GameSpy voice SDK uses (gvSetCodec(3) at 16 kHz,
	speex_wb_mode 0x1235A3F4, quality 4).
=============================================================================*/

#include "OnlineSubsystemGameSpy.h"
#include "Port3240_Speex.h"

namespace HuxSpeex
{

extern const float h0[64];	// exe 0x1235A8B0 (QMF analysis/synthesis filters)
extern const float h1[64];	// exe 0x1235A9B0

#define QMF_ORDER 64
#define VERY_SMALL 1e-15f

/** sb_celp.h SBEncState: 248 bytes followed by the scratch stack (allocated with 0x7DF8 bytes in total) */
struct SBEncState
{
	const SpeexMode *mode;	// +0
	void *st_low;			// +4
	int full_frame_size;	// +8
	int frame_size;			// +12
	int subframeSize;		// +16
	int nbSubframes;		// +20
	int windowSize;			// +24
	int lpcSize;			// +28
	int bufSize;			// +32
	int first;				// +36
	float lag_factor;		// +40
	float lpc_floor;		// +44
	float gamma1;			// +48
	float gamma2;			// +52
	char *stack;			// +56
	float *x0d, *x1d;		// +60, +64
	float *high;			// +68
	float *y0, *y1;			// +72, +76
	float *h0_mem, *h1_mem, *g0_mem, *g1_mem;	// +80..+92
	float *excBuf;			// +96
	float *exc;				// +100
	float *buf;				// +104
	float *res;				// +108
	float *sw;				// +112
	float *target;			// +116
	float *window;			// +120
	float *lagWindow;		// +124
	float *autocorr;		// +128
	float *rc;				// +132
	float *lpc;				// +136
	float *lsp;				// +140
	float *qlsp;			// +144
	float *old_lsp;			// +148
	float *old_qlsp;		// +152
	float *interp_lsp;		// +156
	float *interp_qlsp;		// +160
	float *interp_lpc;		// +164
	float *interp_qlpc;		// +168
	float *bw_lpc1;			// +172
	float *bw_lpc2;			// +176
	float *mem_sp;			// +180
	float *mem_sp2;			// +184
	float *mem_sw;			// +188
	float *pi_gain;			// +192
	float vbr_quality;		// +196
	int vbr_enabled;		// +200
	int abr_enabled;		// +204
	float abr_drift;		// +208
	float abr_drift2;		// +212
	float abr_count;		// +216
	int vad_enabled;		// +220
	float relative_quality;	// +224
	const SpeexSubmode * const *submodes;	// +228
	int submodeID;			// +232
	int submodeSelect;		// +236
	int complexity;			// +240
	int sampling_rate;		// +244
};

/** sb_celp.h SBDecState: 116 bytes followed by the scratch stack (allocated with 0x5E34 bytes in total) */
struct SBDecState
{
	const SpeexMode *mode;	// +0
	void *st_low;			// +4
	int full_frame_size;	// +8
	int frame_size;			// +12
	int subframeSize;		// +16
	int nbSubframes;		// +20
	int lpcSize;			// +24
	int first;				// +28
	int sampling_rate;		// +32
	int lpc_enh_enabled;	// +36
	char *stack;			// +40
	float *x0d, *x1d;		// +44, +48
	float *high;			// +52
	float *y0, *y1;			// +56, +60
	float *h0_mem, *h1_mem, *g0_mem, *g1_mem;	// +64..+76
	float *exc;				// +80
	float *qlsp;			// +84
	float *old_qlsp;		// +88
	float *interp_qlsp;		// +92
	float *interp_qlpc;		// +96
	float *mem_sp;			// +100
	float *pi_gain;			// +104
	const SpeexSubmode * const *submodes;	// +108
	int submodeID;			// +112
};

#define SUBMODE(x) st->submodes[st->submodeID]->x

/** exe 0x109243A0 */
void *sb_encoder_init(const SpeexMode *m)
{
	int i;
	SBEncState *st;
	const SpeexSBMode *mode;

	st = (SBEncState*)speex_alloc(sizeof(SBEncState) + 8000 * sizeof(float));	// exe: 0x7DF8 bytes
	st->mode = m;
	mode = (const SpeexSBMode*)m->mode;

	st->stack = ((char*)st) + sizeof(SBEncState);

	st->st_low = speex_encoder_init(mode->nb_mode);
	st->full_frame_size = 2 * mode->frameSize;
	st->frame_size = mode->frameSize;
	st->subframeSize = mode->subframeSize;
	st->nbSubframes = mode->frameSize / mode->subframeSize;
	st->windowSize = st->frame_size * 3 / 2;
	st->lpcSize = mode->lpcSize;
	st->bufSize = mode->bufSize;

	st->submodes = mode->submodes;
	st->submodeSelect = st->submodeID = mode->defaultSubmode;

	{
		int tmp = 9;
		speex_encoder_ctl(st->st_low, SPEEX_SET_QUALITY, &tmp);
	}

	st->lag_factor = mode->lag_factor;
	st->lpc_floor = mode->lpc_floor;
	st->gamma1 = mode->gamma1;
	st->gamma2 = mode->gamma2;
	st->first = 1;

	st->x0d = SPX_PUSH(st->stack, st->frame_size, float);
	st->x1d = SPX_PUSH(st->stack, st->frame_size, float);
	st->high = SPX_PUSH(st->stack, st->full_frame_size, float);
	st->y0 = SPX_PUSH(st->stack, st->full_frame_size, float);
	st->y1 = SPX_PUSH(st->stack, st->full_frame_size, float);

	st->h0_mem = SPX_PUSH(st->stack, QMF_ORDER, float);
	st->h1_mem = SPX_PUSH(st->stack, QMF_ORDER, float);
	st->g0_mem = SPX_PUSH(st->stack, QMF_ORDER, float);
	st->g1_mem = SPX_PUSH(st->stack, QMF_ORDER, float);

	st->buf = SPX_PUSH(st->stack, st->windowSize, float);
	st->excBuf = SPX_PUSH(st->stack, st->bufSize, float);
	st->exc = st->excBuf + st->bufSize - st->windowSize;

	st->res = SPX_PUSH(st->stack, st->frame_size, float);
	st->sw = SPX_PUSH(st->stack, st->frame_size, float);
	st->target = SPX_PUSH(st->stack, st->frame_size, float);
	/*Asymmetric "pseudo-Hamming" window*/
	{
		int part1, part2;
		part1 = st->subframeSize * 7 / 2;
		part2 = st->subframeSize * 5 / 2;
		st->window = SPX_PUSH(st->stack, st->windowSize, float);
		for( i = 0; i < part1; i++ )
			st->window[i] = (float)(.54 - .46 * cos(SPX_M_PI * i / part1));
		for( i = 0; i < part2; i++ )
			st->window[part1 + i] = (float)(.54 + .46 * cos(SPX_M_PI * i / part2));
	}

	st->lagWindow = SPX_PUSH(st->stack, st->lpcSize + 1, float);
	for( i = 0; i < st->lpcSize + 1; i++ )
		st->lagWindow[i] = (float)exp(-.5 * (2 * SPX_M_PI * st->lag_factor * i) * (2 * SPX_M_PI * st->lag_factor * i));

	st->rc = SPX_PUSH(st->stack, st->lpcSize, float);
	st->autocorr = SPX_PUSH(st->stack, st->lpcSize + 1, float);
	st->lpc = SPX_PUSH(st->stack, st->lpcSize + 1, float);
	st->bw_lpc1 = SPX_PUSH(st->stack, st->lpcSize + 1, float);
	st->bw_lpc2 = SPX_PUSH(st->stack, st->lpcSize + 1, float);
	st->lsp = SPX_PUSH(st->stack, st->lpcSize, float);
	st->qlsp = SPX_PUSH(st->stack, st->lpcSize, float);
	st->old_lsp = SPX_PUSH(st->stack, st->lpcSize, float);
	st->old_qlsp = SPX_PUSH(st->stack, st->lpcSize, float);
	st->interp_lsp = SPX_PUSH(st->stack, st->lpcSize, float);
	st->interp_qlsp = SPX_PUSH(st->stack, st->lpcSize, float);
	st->interp_lpc = SPX_PUSH(st->stack, st->lpcSize + 1, float);
	st->interp_qlpc = SPX_PUSH(st->stack, st->lpcSize + 1, float);
	st->pi_gain = SPX_PUSH(st->stack, st->nbSubframes, float);

	st->mem_sp = SPX_PUSH(st->stack, st->lpcSize, float);
	st->mem_sp2 = SPX_PUSH(st->stack, st->lpcSize, float);
	st->mem_sw = SPX_PUSH(st->stack, st->lpcSize, float);

	st->vbr_quality = 8;
	st->vbr_enabled = 0;
	st->vad_enabled = 0;
	st->abr_enabled = 0;
	st->relative_quality = 0;

	st->complexity = 2;
	speex_encoder_ctl(st->st_low, SPEEX_GET_SAMPLING_RATE, &st->sampling_rate);
	st->sampling_rate *= 2;

	return st;
}

/** exe 0x10924FE0 */
void sb_encoder_destroy(void *state)
{
	SBEncState *st = (SBEncState*)state;
	speex_encoder_destroy(st->st_low);
	speex_free(st);
}

/** exe 0x10925010 */
int sb_encode(void *state, float *in, SpeexBits *bits)
{
	SBEncState *st;
	int i, roots, sub;
	char *stack;
	float *mem, *innov, *syn_resp;
	float *low_pi_gain, *low_exc, *low_innov;
	const SpeexSBMode *mode;
	int dtx;

	st = (SBEncState*)state;
	stack = st->stack;
	mode = (const SpeexSBMode*)(st->mode->mode);

	/* Compute the two sub-bands by filtering with h0 and h1*/
	qmf_decomp(in, h0, st->x0d, st->x1d, st->full_frame_size, QMF_ORDER, st->h0_mem, stack);

	/* Encode the narrowband part*/
	speex_encode(st->st_low, st->x0d, bits);

	/* High-band buffering / sync with low band */
	for( i = 0; i < st->windowSize - st->frame_size; i++ )
		st->high[i] = st->high[st->frame_size + i];
	for( i = 0; i < st->frame_size; i++ )
		st->high[st->windowSize - st->frame_size + i] = st->x1d[i];

	speex_move(st->excBuf, st->excBuf + st->frame_size, (st->bufSize - st->frame_size) * sizeof(float));

	low_pi_gain = SPX_PUSH(stack, st->nbSubframes, float);
	low_exc = SPX_PUSH(stack, st->frame_size, float);
	low_innov = SPX_PUSH(stack, st->frame_size, float);
	speex_encoder_ctl(st->st_low, SPEEX_GET_PI_GAIN, low_pi_gain);
	speex_encoder_ctl(st->st_low, SPEEX_GET_EXC, low_exc);
	speex_encoder_ctl(st->st_low, SPEEX_GET_INNOV, low_innov);

	speex_encoder_ctl(st->st_low, SPEEX_GET_LOW_MODE, &dtx);

	if( dtx == 0 )
		dtx = 1;
	else
		dtx = 0;

	/* Start encoding the high-band */
	for( i = 0; i < st->windowSize; i++ )
		st->buf[i] = st->high[i] * st->window[i];

	/* Compute auto-correlation */
	_spx_autocorr(st->buf, st->autocorr, st->lpcSize + 1, st->windowSize);

	st->autocorr[0] += 1;	/* prevents NANs */
	st->autocorr[0] *= st->lpc_floor;	/* Noise floor in auto-correlation domain */
	/* Lag windowing: equivalent to filtering in the power-spectrum domain */
	for( i = 0; i < st->lpcSize + 1; i++ )
		st->autocorr[i] *= st->lagWindow[i];

	/* Levinson-Durbin */
	wld(st->lpc + 1, st->autocorr, st->rc, st->lpcSize);
	st->lpc[0] = 1;

	/* LPC to LSPs (x-domain) transform */
	roots = lpc_to_lsp(st->lpc, st->lpcSize, st->lsp, 15, 0.2f, stack);
	if( roots != st->lpcSize )
	{
		roots = lpc_to_lsp(st->lpc, st->lpcSize, st->lsp, 11, 0.02f, stack);
		if( roots != st->lpcSize )
		{
			/*If we can't find all LSP's, do some damage control and use a flat filter*/
			for( i = 0; i < st->lpcSize; i++ )
			{
				st->lsp[i] = (float)cos(SPX_M_PI * ((float)(i + 1)) / (st->lpcSize + 1));
			}
		}
	}

	/* x-domain to angle domain*/
	for( i = 0; i < st->lpcSize; i++ )
		st->lsp[i] = (float)acos(st->lsp[i]);

	/* VBR code */
	if( (st->vbr_enabled || st->vad_enabled) && !dtx )
	{
		float e_low = 0, e_high = 0;
		float ratio;
		if( st->abr_enabled )
		{
			float qual_change = 0;
			if( st->abr_drift2 * st->abr_drift > 0 )
			{
				/* Only adapt if long-term and short-term drift are the same sign */
				qual_change = (float)(-.00001 * st->abr_drift / (1 + st->abr_count));
				if( qual_change > .1 )
					qual_change = .1f;
				if( qual_change < -.1 )
					qual_change = -.1f;
			}
			st->vbr_quality += qual_change;
			if( st->vbr_quality > 10 )
				st->vbr_quality = 10;
			if( st->vbr_quality < 0 )
				st->vbr_quality = 0;
		}

		for( i = 0; i < st->frame_size; i++ )
		{
			e_low += st->x0d[i] * st->x0d[i];
			e_high += st->high[i] * st->high[i];
		}
		ratio = (float)log((1 + e_high) / (1 + e_low));
		speex_encoder_ctl(st->st_low, SPEEX_GET_RELATIVE_QUALITY, &st->relative_quality);
		if( ratio < -4 )
			ratio = -4;
		if( ratio > 2 )
			ratio = 2;
		/*if (ratio>-2)*/
		if( st->vbr_enabled )
		{
			int modeid;
			modeid = mode->nb_modes - 1;
			st->relative_quality = (float)(st->relative_quality + 1.0 * (ratio + 2));
			if( st->relative_quality < -1 )
				st->relative_quality = -1;
			while( modeid )
			{
				int v1;
				float thresh;
				v1 = (int)floor(st->vbr_quality);
				if( v1 == 10 )
					thresh = mode->vbr_thresh[modeid][v1];
				else
					thresh = (st->vbr_quality - v1) * mode->vbr_thresh[modeid][v1 + 1] +
							 (1 + v1 - st->vbr_quality) * mode->vbr_thresh[modeid][v1];
				if( st->relative_quality >= thresh )
					break;
				modeid--;
			}
			speex_encoder_ctl(state, SPEEX_SET_HIGH_MODE, &modeid);
			if( st->abr_enabled )
			{
				int bitrate;
				speex_encoder_ctl(state, SPEEX_GET_BITRATE, &bitrate);
				st->abr_drift += (bitrate - st->abr_enabled);
				st->abr_drift2 = (float)(.95 * st->abr_drift2 + .05 * (bitrate - st->abr_enabled));
				st->abr_count += 1.0;
			}
		}
		else
		{
			/* VAD only */
			int modeid;
			if( st->relative_quality < 2.0 )
				modeid = 1;
			else
				modeid = st->submodeSelect;
			/*speex_encoder_ctl(state, SPEEX_SET_MODE, &mode);*/
			st->submodeID = modeid;
		}
	}

	speex_bits_pack(bits, 1, 1);
	if( dtx )
		speex_bits_pack(bits, 0, SB_SUBMODE_BITS);
	else
		speex_bits_pack(bits, st->submodeID, SB_SUBMODE_BITS);

	/* If null mode (no transmission), just set a couple things to zero*/
	if( dtx || st->submodes[st->submodeID] == NULL )
	{
		for( i = 0; i < st->frame_size; i++ )
			st->exc[i] = st->sw[i] = VERY_SMALL;

		for( i = 0; i < st->lpcSize; i++ )
			st->mem_sw[i] = 0;
		st->first = 1;

		/* Final signal synthesis from excitation (the exe passes subframeSize as the length, 1.0.4 behaviour) */
		iir_mem2(st->exc, st->interp_qlpc, st->high, st->subframeSize, st->lpcSize, st->mem_sp);

		/* Reconstruct the original */
		fir_mem_up(st->x0d, h0, st->y0, st->full_frame_size, QMF_ORDER, st->g0_mem, stack);
		fir_mem_up(st->high, h1, st->y1, st->full_frame_size, QMF_ORDER, st->g1_mem, stack);

		for( i = 0; i < st->full_frame_size; i++ )
			in[i] = 2 * (st->y0[i] - st->y1[i]);

		if( dtx )
			return 0;
		else
			return 1;
	}

	/* LSP quantization */
	SUBMODE(lsp_quant)(st->lsp, st->qlsp, st->lpcSize, bits);

	if( st->first )
	{
		for( i = 0; i < st->lpcSize; i++ )
			st->old_lsp[i] = st->lsp[i];
		for( i = 0; i < st->lpcSize; i++ )
			st->old_qlsp[i] = st->qlsp[i];
	}

	mem = SPX_PUSH(stack, st->lpcSize, float);
	syn_resp = SPX_PUSH(stack, st->subframeSize, float);
	innov = SPX_PUSH(stack, st->subframeSize, float);

	for( sub = 0; sub < st->nbSubframes; sub++ )
	{
		float *exc, *sp, *res, *target, *sw, tmp, filter_ratio;
		int offset;
		float rl, rh, eh = 0, el = 0;
		int fold;

		offset = st->subframeSize * sub;
		sp = st->high + offset;
		exc = st->exc + offset;
		res = st->res + offset;
		target = st->target + offset;
		sw = st->sw + offset;

		/* LSP interpolation (quantized and unquantized) */
		tmp = (float)((1.0 + sub) / st->nbSubframes);
		for( i = 0; i < st->lpcSize; i++ )
			st->interp_lsp[i] = (1 - tmp) * st->old_lsp[i] + tmp * st->lsp[i];
		for( i = 0; i < st->lpcSize; i++ )
			st->interp_qlsp[i] = (1 - tmp) * st->old_qlsp[i] + tmp * st->qlsp[i];

		lsp_enforce_margin(st->interp_lsp, st->lpcSize, .05f);
		lsp_enforce_margin(st->interp_qlsp, st->lpcSize, .05f);

		/* Compute interpolated LPCs (unquantized) */
		for( i = 0; i < st->lpcSize; i++ )
			st->interp_lsp[i] = (float)cos(st->interp_lsp[i]);
		for( i = 0; i < st->lpcSize; i++ )
			st->interp_qlsp[i] = (float)cos(st->interp_qlsp[i]);

		lsp_to_lpc(st->interp_lsp, st->interp_lpc, st->lpcSize, stack);
		lsp_to_lpc(st->interp_qlsp, st->interp_qlpc, st->lpcSize, stack);

		bw_lpc(st->gamma1, st->interp_lpc, st->bw_lpc1, st->lpcSize);
		bw_lpc(st->gamma2, st->interp_lpc, st->bw_lpc2, st->lpcSize);

		/* Compute mid-band (4000 Hz for wideband) response of low-band and high-band filters */
		rh = 0;
		tmp = 1;
		st->pi_gain[sub] = 0;
		for( i = 0; i <= st->lpcSize; i++ )
		{
			rh += tmp * st->interp_qlpc[i];
			tmp = -tmp;
			st->pi_gain[sub] += st->interp_qlpc[i];
		}
		rl = low_pi_gain[sub];
		rl = (float)(1 / (fabs(rl) + .01));
		rh = (float)(1 / (fabs(rh) + .01));
		/* Compute ratio, will help predict the gain */
		filter_ratio = (float)(fabs(.01 + rh) / (.01 + fabs(rl)));

		fold = filter_ratio < 5;
		fold = 0;

		/* Compute "real excitation" */
		fir_mem2(sp, st->interp_qlpc, exc, st->subframeSize, st->lpcSize, st->mem_sp2);
		/* Compute energy of low-band and high-band excitation */
		for( i = 0; i < st->subframeSize; i++ )
			eh += exc[i] * exc[i];

		if( !SUBMODE(innovation_quant) )	/* 1 for spectral folding excitation, 0 for stochastic */
		{
			float g;
			for( i = 0; i < st->subframeSize; i++ )
				el += low_innov[offset + i] * low_innov[offset + i];

			/* Gain to use if we want to use the low-band excitation for high-band */
			g = eh / (.01f + el);
			g = (float)sqrt(g);

			g *= filter_ratio;

			/* Gain quantization */
			{
				int quant = (int)floor(10.5 + 8.0 * log((g + .0001)));
				if( quant < 0 )
					quant = 0;
				if( quant > 31 )
					quant = 31;
				speex_bits_pack(bits, quant, 5);
				g = (float)(.1 * exp(quant / 9.4));	// computed and discarded by the exe
			}
		}
		else
		{
			float gc, scale, scale_1;

			for( i = 0; i < st->subframeSize; i++ )
				el += low_exc[offset + i] * low_exc[offset + i];

			gc = (float)(sqrt(1 + eh) * filter_ratio / sqrt((1 + el) * st->subframeSize));
			{
				int qgc = (int)floor(.5 + 3.7 * (log(gc) + 2));
				if( qgc < 0 )
					qgc = 0;
				if( qgc > 15 )
					qgc = 15;
				speex_bits_pack(bits, qgc, 4);
				gc = (float)exp((1 / 3.7) * qgc - 2);
			}

			scale = (float)(gc * sqrt(1 + el) / filter_ratio);
			scale_1 = 1 / scale;

			for( i = 0; i < st->subframeSize; i++ )
				exc[i] = 0;
			exc[0] = 1;
			syn_percep_zero(exc, st->interp_qlpc, st->bw_lpc1, st->bw_lpc2, syn_resp, st->subframeSize, st->lpcSize, stack);

			/* Reset excitation */
			for( i = 0; i < st->subframeSize; i++ )
				exc[i] = 0;

			/* Compute zero response (ringing) of A(z/g1) / ( A(z/g2) * Aq(z) ) */
			for( i = 0; i < st->lpcSize; i++ )
				mem[i] = st->mem_sp[i];
			iir_mem2(exc, st->interp_qlpc, exc, st->subframeSize, st->lpcSize, mem);

			for( i = 0; i < st->lpcSize; i++ )
				mem[i] = st->mem_sw[i];
			filter_mem2(exc, st->bw_lpc1, st->bw_lpc2, res, st->subframeSize, st->lpcSize, mem);

			/* Compute weighted signal */
			for( i = 0; i < st->lpcSize; i++ )
				mem[i] = st->mem_sw[i];
			filter_mem2(sp, st->bw_lpc1, st->bw_lpc2, sw, st->subframeSize, st->lpcSize, mem);

			/* Compute target signal */
			for( i = 0; i < st->subframeSize; i++ )
				target[i] = sw[i] - res[i];

			for( i = 0; i < st->subframeSize; i++ )
				exc[i] = 0;

			for( i = 0; i < st->subframeSize; i++ )
				target[i] *= scale_1;

			/* Reset excitation */
			for( i = 0; i < st->subframeSize; i++ )
				innov[i] = 0;

			SUBMODE(innovation_quant)(target, st->interp_qlpc, st->bw_lpc1, st->bw_lpc2, SUBMODE(innovation_params),
									  st->lpcSize, st->subframeSize, innov, syn_resp, bits, stack, (st->complexity + 1) >> 1);
			for( i = 0; i < st->subframeSize; i++ )
				exc[i] += innov[i] * scale;

			if( SUBMODE(double_codebook) )
			{
				char *tmp_stack = stack;
				float *innov2 = SPX_PUSH(tmp_stack, st->subframeSize, float);
				for( i = 0; i < st->subframeSize; i++ )
					innov2[i] = 0;
				for( i = 0; i < st->subframeSize; i++ )
					target[i] = (float)(target[i] * 2.5);
				SUBMODE(innovation_quant)(target, st->interp_qlpc, st->bw_lpc1, st->bw_lpc2, SUBMODE(innovation_params),
										  st->lpcSize, st->subframeSize, innov2, syn_resp, bits, tmp_stack, (st->complexity + 1) >> 1);
				for( i = 0; i < st->subframeSize; i++ )
					innov2[i] = (float)(innov2[i] * (scale * (1 / 2.5)));
				for( i = 0; i < st->subframeSize; i++ )
					exc[i] += innov2[i];
			}
		}

		/*Keep the previous memory*/
		for( i = 0; i < st->lpcSize; i++ )
			mem[i] = st->mem_sp[i];
		/* Final signal synthesis from excitation */
		iir_mem2(exc, st->interp_qlpc, sp, st->subframeSize, st->lpcSize, st->mem_sp);

		/* Compute weighted signal again, from synthesized speech (not sure it's the right thing) */
		filter_mem2(sp, st->bw_lpc1, st->bw_lpc2, sw, st->subframeSize, st->lpcSize, st->mem_sw);
	}

	/* Reconstruct the original */
	fir_mem_up(st->x0d, h0, st->y0, st->full_frame_size, QMF_ORDER, st->g0_mem, stack);
	fir_mem_up(st->high, h1, st->y1, st->full_frame_size, QMF_ORDER, st->g1_mem, stack);

	for( i = 0; i < st->full_frame_size; i++ )
		in[i] = 2 * (st->y0[i] - st->y1[i]);
	for( i = 0; i < st->lpcSize; i++ )
		st->old_lsp[i] = st->lsp[i];
	for( i = 0; i < st->lpcSize; i++ )
		st->old_qlsp[i] = st->qlsp[i];

	st->first = 0;

	return 1;
}

/** exe 0x10926BC0 */
void *sb_decoder_init(const SpeexMode *m)
{
	SBDecState *st;
	const SpeexSBMode *mode;
	st = (SBDecState*)speex_alloc(sizeof(SBDecState) + 6000 * sizeof(float));	// exe: 0x5E34 bytes
	st->mode = m;
	mode = (const SpeexSBMode*)m->mode;

	st->stack = ((char*)st) + sizeof(SBDecState);

	st->st_low = speex_decoder_init(mode->nb_mode);
	st->full_frame_size = 2 * mode->frameSize;
	st->frame_size = mode->frameSize;
	st->subframeSize = mode->subframeSize;
	st->nbSubframes = mode->frameSize / mode->subframeSize;
	st->lpcSize = 8;
	speex_decoder_ctl(st->st_low, SPEEX_GET_SAMPLING_RATE, &st->sampling_rate);
	st->sampling_rate *= 2;

	st->submodes = mode->submodes;
	st->submodeID = mode->defaultSubmode;

	st->first = 1;

	st->x0d = SPX_PUSH(st->stack, st->frame_size, float);
	st->x1d = SPX_PUSH(st->stack, st->frame_size, float);
	st->high = SPX_PUSH(st->stack, st->full_frame_size, float);
	st->y0 = SPX_PUSH(st->stack, st->full_frame_size, float);
	st->y1 = SPX_PUSH(st->stack, st->full_frame_size, float);

	st->h0_mem = SPX_PUSH(st->stack, QMF_ORDER, float);
	st->h1_mem = SPX_PUSH(st->stack, QMF_ORDER, float);
	st->g0_mem = SPX_PUSH(st->stack, QMF_ORDER, float);
	st->g1_mem = SPX_PUSH(st->stack, QMF_ORDER, float);

	st->exc = SPX_PUSH(st->stack, st->frame_size, float);

	st->qlsp = SPX_PUSH(st->stack, st->lpcSize, float);
	st->old_qlsp = SPX_PUSH(st->stack, st->lpcSize, float);
	st->interp_qlsp = SPX_PUSH(st->stack, st->lpcSize, float);
	st->interp_qlpc = SPX_PUSH(st->stack, st->lpcSize + 1, float);

	st->pi_gain = SPX_PUSH(st->stack, st->nbSubframes, float);
	st->mem_sp = SPX_PUSH(st->stack, 2 * st->lpcSize, float);

	st->lpc_enh_enabled = 0;

	return st;
}

/** exe 0x109270F0 */
void sb_decoder_destroy(void *state)
{
	SBDecState *st;
	st = (SBDecState*)state;
	speex_decoder_destroy(st->st_low);
	speex_free(state);
}

/** exe 0x10927EE0 */
static void sb_decode_lost(SBDecState *st, float *out, int dtx, char *stack)
{
	int i;
	float *awk1, *awk2, *awk3;
	int saved_modeid = 0;

	if( dtx )
	{
		saved_modeid = st->submodeID;
		st->submodeID = 1;
	}
	else
	{
		bw_lpc(0.99f, st->interp_qlpc, st->interp_qlpc, st->lpcSize);
	}

	st->first = 1;

	awk1 = SPX_PUSH(stack, st->lpcSize + 1, float);
	awk2 = SPX_PUSH(stack, st->lpcSize + 1, float);
	awk3 = SPX_PUSH(stack, st->lpcSize + 1, float);

	if( st->lpc_enh_enabled )
	{
		float k1, k2, k3;
		if( st->submodes[st->submodeID] != NULL )
		{
			k1 = SUBMODE(lpc_enh_k1);
			k2 = SUBMODE(lpc_enh_k2);
		}
		else
		{
			k1 = k2 = .7f;
		}
		k3 = k1 - k2;
		if( !st->lpc_enh_enabled )
		{
			k1 = k2;
			k3 = 0;
		}
		bw_lpc(k1, st->interp_qlpc, awk1, st->lpcSize);
		bw_lpc(k2, st->interp_qlpc, awk2, st->lpcSize);
		bw_lpc(k3, st->interp_qlpc, awk3, st->lpcSize);
	}

	/* Final signal synthesis from excitation */
	if( !dtx )
	{
		for( i = 0; i < st->frame_size; i++ )
			st->exc[i] = (float)(st->exc[i] * .9);
	}

	for( i = 0; i < st->frame_size; i++ )
		st->high[i] = st->exc[i];

	if( st->lpc_enh_enabled )
	{
		/* Use enhanced LPC filter */
		filter_mem2(st->high, awk2, awk1, st->high, st->frame_size, st->lpcSize, st->mem_sp + st->lpcSize);
		filter_mem2(st->high, awk3, st->interp_qlpc, st->high, st->frame_size, st->lpcSize, st->mem_sp);
	}
	else
	{
		/* Use regular filter */
		for( i = 0; i < st->lpcSize; i++ )
			st->mem_sp[st->lpcSize + i] = 0;
		iir_mem2(st->high, st->interp_qlpc, st->high, st->frame_size, st->lpcSize, st->mem_sp);
	}

	/* Reconstruct the original */
	fir_mem_up(st->x0d, h0, st->y0, st->full_frame_size, QMF_ORDER, st->g0_mem, stack);
	fir_mem_up(st->high, h1, st->y1, st->full_frame_size, QMF_ORDER, st->g1_mem, stack);

	for( i = 0; i < st->full_frame_size; i++ )
		out[i] = 2 * (st->y0[i] - st->y1[i]);

	if( dtx )
	{
		st->submodeID = saved_modeid;
	}
}

/** exe 0x10927120 */
int sb_decode(void *state, SpeexBits *bits, float *out)
{
	int i, sub;
	SBDecState *st;
	int wideband;
	int ret;
	char *stack;
	float *low_pi_gain, *low_exc, *low_innov;
	float *awk1, *awk2, *awk3;
	int dtx;
	const SpeexSBMode *mode;

	st = (SBDecState*)state;
	stack = st->stack;
	mode = (const SpeexSBMode*)(st->mode->mode);

	/* Decode the low-band */
	ret = speex_decode(st->st_low, bits, st->x0d);

	speex_decoder_ctl(st->st_low, SPEEX_GET_DTX_STATUS, &dtx);

	/* If error decoding the narrowband part, propagate error */
	if( ret != 0 )
	{
		return ret;
	}

	if( !bits )
	{
		sb_decode_lost(st, out, dtx, stack);
		return 0;
	}

	/*Check "wideband bit"*/
	if( speex_bits_remaining(bits) > 0 )
		wideband = speex_bits_peek(bits);
	else
		wideband = 0;
	if( wideband )
	{
		/*Regular wideband frame, read the submode*/
		wideband = speex_bits_unpack_unsigned(bits, 1);
		st->submodeID = speex_bits_unpack_unsigned(bits, SB_SUBMODE_BITS);
	}
	else
	{
		/*Was a narrowband frame, set "null submode"*/
		st->submodeID = 0;
	}
	if( st->submodeID != 0 && st->submodes[st->submodeID] == NULL )
	{
		speex_warning("Invalid mode encountered: corrupted stream?");
		return -2;
	}

	/* If null mode (no transmission), just set a couple things to zero*/
	if( st->submodes[st->submodeID] == NULL )
	{
		if( dtx )
		{
			sb_decode_lost(st, out, 1, stack);
			return 0;
		}

		for( i = 0; i < st->frame_size; i++ )
			st->exc[i] = VERY_SMALL;

		st->first = 1;

		/* Final signal synthesis from excitation */
		iir_mem2(st->exc, st->interp_qlpc, st->high, st->frame_size, st->lpcSize, st->mem_sp);

		fir_mem_up(st->x0d, h0, st->y0, st->full_frame_size, QMF_ORDER, st->g0_mem, stack);
		fir_mem_up(st->high, h1, st->y1, st->full_frame_size, QMF_ORDER, st->g1_mem, stack);

		for( i = 0; i < st->full_frame_size; i++ )
			out[i] = 2 * (st->y0[i] - st->y1[i]);

		return 0;
	}

	for( i = 0; i < st->frame_size; i++ )
		st->exc[i] = 0;

	low_pi_gain = SPX_PUSH(stack, st->nbSubframes, float);
	low_exc = SPX_PUSH(stack, st->frame_size, float);
	low_innov = SPX_PUSH(stack, st->frame_size, float);
	speex_decoder_ctl(st->st_low, SPEEX_GET_PI_GAIN, low_pi_gain);
	speex_decoder_ctl(st->st_low, SPEEX_GET_EXC, low_exc);
	speex_decoder_ctl(st->st_low, SPEEX_GET_INNOV, low_innov);

	SUBMODE(lsp_unquant)(st->qlsp, st->lpcSize, bits);

	if( st->first )
	{
		for( i = 0; i < st->lpcSize; i++ )
			st->old_qlsp[i] = st->qlsp[i];
	}

	awk1 = SPX_PUSH(stack, st->lpcSize + 1, float);
	awk2 = SPX_PUSH(stack, st->lpcSize + 1, float);
	awk3 = SPX_PUSH(stack, st->lpcSize + 1, float);

	for( sub = 0; sub < st->nbSubframes; sub++ )
	{
		float *exc, *sp, tmp, filter_ratio, el = 0;
		int offset;
		float rl = 0, rh = 0;

		offset = st->subframeSize * sub;
		sp = st->high + offset;
		exc = st->exc + offset;

		/* LSP interpolation */
		tmp = (float)((1.0 + sub) / st->nbSubframes);
		for( i = 0; i < st->lpcSize; i++ )
			st->interp_qlsp[i] = (1 - tmp) * st->old_qlsp[i] + tmp * st->qlsp[i];

		lsp_enforce_margin(st->interp_qlsp, st->lpcSize, .05f);

		/* LSP to LPC */
		for( i = 0; i < st->lpcSize; i++ )
			st->interp_qlsp[i] = (float)cos(st->interp_qlsp[i]);
		lsp_to_lpc(st->interp_qlsp, st->interp_qlpc, st->lpcSize, stack);

		if( st->lpc_enh_enabled )
		{
			float k1, k2, k3;
			k1 = SUBMODE(lpc_enh_k1);
			k2 = SUBMODE(lpc_enh_k2);
			k3 = k1 - k2;
			bw_lpc(k1, st->interp_qlpc, awk1, st->lpcSize);
			bw_lpc(k2, st->interp_qlpc, awk2, st->lpcSize);
			bw_lpc(k3, st->interp_qlpc, awk3, st->lpcSize);
		}

		/* Calculate reponse ratio between the low and high filter in the middle
		   of the band (4000 Hz) */

		tmp = 1;
		st->pi_gain[sub] = 0;
		for( i = 0; i <= st->lpcSize; i++ )
		{
			rh += tmp * st->interp_qlpc[i];
			tmp = -tmp;
			st->pi_gain[sub] += st->interp_qlpc[i];
		}
		rl = low_pi_gain[sub];
		rl = (float)(1 / (fabs(rl) + .01));
		rh = (float)(1 / (fabs(rh) + .01));
		filter_ratio = (float)(fabs(.01 + rh) / (.01 + fabs(rl)));

		for( i = 0; i < st->subframeSize; i++ )
			exc[i] = 0;
		if( !SUBMODE(innovation_unquant) )
		{
			float g;
			int quant;

			for( i = 0; i < st->subframeSize; i++ )
				el += low_innov[offset + i] * low_innov[offset + i];
			quant = speex_bits_unpack_unsigned(bits, 5);
			g = (float)exp(((double)quant - 10) / 8.0);

			g /= filter_ratio;

			/* High-band excitation using the low-band excitation and a gain */
			for( i = 0; i < st->subframeSize; i++ )
				exc[i] = mode->folding_gain * g * low_innov[offset + i];
		}
		else
		{
			float gc, scale;
			int qgc = speex_bits_unpack_unsigned(bits, 4);
			for( i = 0; i < st->subframeSize; i++ )
				el += low_exc[offset + i] * low_exc[offset + i];

			gc = (float)exp((1 / 3.7) * qgc - 2);

			scale = (float)(gc * sqrt(1 + el) / filter_ratio);

			SUBMODE(innovation_unquant)(exc, SUBMODE(innovation_params), st->subframeSize, bits, stack);
			for( i = 0; i < st->subframeSize; i++ )
				exc[i] *= scale;

			if( SUBMODE(double_codebook) )
			{
				char *tmp_stack = stack;
				float *innov2 = SPX_PUSH(tmp_stack, st->subframeSize, float);
				for( i = 0; i < st->subframeSize; i++ )
					innov2[i] = 0;
				SUBMODE(innovation_unquant)(innov2, SUBMODE(innovation_params), st->subframeSize, bits, tmp_stack);
				for( i = 0; i < st->subframeSize; i++ )
					innov2[i] = (float)(innov2[i] * (scale * (1 / 2.5)));
				for( i = 0; i < st->subframeSize; i++ )
					exc[i] += innov2[i];
			}
		}

		for( i = 0; i < st->subframeSize; i++ )
			sp[i] = exc[i];
		if( st->lpc_enh_enabled )
		{
			/* Use enhanced LPC filter */
			filter_mem2(sp, awk2, awk1, sp, st->subframeSize, st->lpcSize, st->mem_sp + st->lpcSize);
			filter_mem2(sp, awk3, st->interp_qlpc, sp, st->subframeSize, st->lpcSize, st->mem_sp);
		}
		else
		{
			/* Use regular filter */
			for( i = 0; i < st->lpcSize; i++ )
				st->mem_sp[st->lpcSize + i] = 0;
			iir_mem2(sp, st->interp_qlpc, sp, st->subframeSize, st->lpcSize, st->mem_sp);
		}
	}

	fir_mem_up(st->x0d, h0, st->y0, st->full_frame_size, QMF_ORDER, st->g0_mem, stack);
	fir_mem_up(st->high, h1, st->y1, st->full_frame_size, QMF_ORDER, st->g1_mem, stack);

	for( i = 0; i < st->full_frame_size; i++ )
		out[i] = 2 * (st->y0[i] - st->y1[i]);

	for( i = 0; i < st->lpcSize; i++ )
		st->old_qlsp[i] = st->qlsp[i];

	st->first = 0;

	return 0;
}

/** exe 0x10928350 */
int sb_encoder_ctl(void *state, int request, void *ptr)
{
	SBEncState *st;
	st = (SBEncState*)state;
	switch( request )
	{
	case SPEEX_GET_FRAME_SIZE:
		(*(int*)ptr) = st->full_frame_size;
		break;
	case SPEEX_SET_HIGH_MODE:
		st->submodeSelect = st->submodeID = (*(int*)ptr);
		break;
	case SPEEX_SET_LOW_MODE:
		speex_encoder_ctl(st->st_low, SPEEX_SET_LOW_MODE, ptr);
		break;
	case SPEEX_SET_DTX:
		speex_encoder_ctl(st->st_low, SPEEX_SET_DTX, ptr);
		break;
	case SPEEX_GET_DTX:
		speex_encoder_ctl(st->st_low, SPEEX_GET_DTX, ptr);
		break;
	case SPEEX_GET_LOW_MODE:
		speex_encoder_ctl(st->st_low, SPEEX_GET_LOW_MODE, ptr);
		break;
	case SPEEX_SET_MODE:
		speex_encoder_ctl(st, SPEEX_SET_QUALITY, ptr);
		break;
	case SPEEX_SET_VBR:
		st->vbr_enabled = (*(int*)ptr);
		speex_encoder_ctl(st->st_low, SPEEX_SET_VBR, ptr);
		break;
	case SPEEX_GET_VBR:
		(*(int*)ptr) = st->vbr_enabled;
		break;
	case SPEEX_SET_VAD:
		st->vad_enabled = (*(int*)ptr);
		speex_encoder_ctl(st->st_low, SPEEX_SET_VAD, ptr);
		break;
	case SPEEX_GET_VAD:
		(*(int*)ptr) = st->vad_enabled;
		break;
	case SPEEX_SET_VBR_QUALITY:
		{
			int q;
			float qual = (float)((*(float*)ptr) + .6);
			st->vbr_quality = (*(float*)ptr);
			if( qual > 10 )
				qual = 10;
			q = (int)floor(.5 + *(float*)ptr);
			if( q > 10 )
				q = 10;
			speex_encoder_ctl(st->st_low, SPEEX_SET_VBR_QUALITY, &qual);
			speex_encoder_ctl(state, SPEEX_SET_QUALITY, &q);
			break;
		}
	case SPEEX_SET_ABR:
		st->abr_enabled = (*(int*)ptr);
		st->vbr_enabled = 1;
		speex_encoder_ctl(st->st_low, SPEEX_SET_VBR, &st->vbr_enabled);
		{
			int i = 10, rate, target;
			float vbr_qual;
			target = (*(int*)ptr);
			while( i >= 0 )
			{
				speex_encoder_ctl(st, SPEEX_SET_QUALITY, &i);
				speex_encoder_ctl(st, SPEEX_GET_BITRATE, &rate);
				if( rate <= target )
					break;
				i--;
			}
			vbr_qual = (float)i;
			if( vbr_qual < 0 )
				vbr_qual = 0;
			speex_encoder_ctl(st, SPEEX_SET_VBR_QUALITY, &vbr_qual);
			st->abr_count = 0;
			st->abr_drift = 0;
			st->abr_drift2 = 0;
		}
		break;
	case SPEEX_GET_ABR:
		(*(int*)ptr) = st->abr_enabled;
		break;
	case SPEEX_SET_QUALITY:
		{
			int nb_qual;
			int quality = (*(int*)ptr);
			if( quality < 0 )
				quality = 0;
			if( quality > 10 )
				quality = 10;
			st->submodeSelect = st->submodeID = ((const SpeexSBMode*)(st->mode->mode))->quality_map[quality];
			nb_qual = ((const SpeexSBMode*)(st->mode->mode))->low_quality_map[quality];
			speex_encoder_ctl(st->st_low, SPEEX_SET_MODE, &nb_qual);
		}
		break;
	case SPEEX_SET_COMPLEXITY:
		speex_encoder_ctl(st->st_low, SPEEX_SET_COMPLEXITY, ptr);
		st->complexity = (*(int*)ptr);
		if( st->complexity < 1 )
			st->complexity = 1;
		break;
	case SPEEX_GET_COMPLEXITY:
		(*(int*)ptr) = st->complexity;
		break;
	case SPEEX_SET_BITRATE:
		{
			int i = 10, rate, target;
			target = (*(int*)ptr);
			while( i >= 0 )
			{
				speex_encoder_ctl(st, SPEEX_SET_QUALITY, &i);
				speex_encoder_ctl(st, SPEEX_GET_BITRATE, &rate);
				if( rate <= target )
					break;
				i--;
			}
		}
		break;
	case SPEEX_GET_BITRATE:
		speex_encoder_ctl(st->st_low, request, ptr);
		if( st->submodes[st->submodeID] )
			(*(int*)ptr) += st->sampling_rate * SUBMODE(bits_per_frame) / st->full_frame_size;
		else
			(*(int*)ptr) += st->sampling_rate * (SB_SUBMODE_BITS + 1) / st->full_frame_size;
		break;
	case SPEEX_SET_SAMPLING_RATE:
		{
			int tmp = (*(int*)ptr);
			st->sampling_rate = tmp;
			tmp >>= 1;
			speex_encoder_ctl(st->st_low, SPEEX_SET_SAMPLING_RATE, &tmp);
		}
		break;
	case SPEEX_GET_SAMPLING_RATE:
		(*(int*)ptr) = st->sampling_rate;
		break;
	case SPEEX_RESET_STATE:
		{
			int i;
			st->first = 1;
			for( i = 0; i < st->lpcSize; i++ )
				st->lsp[i] = (float)((SPX_M_PI * ((float)(i + 1))) / (st->lpcSize + 1));
			for( i = 0; i < st->lpcSize; i++ )
				st->mem_sw[i] = st->mem_sp[i] = st->mem_sp2[i] = 0;
			for( i = 0; i < st->bufSize; i++ )
				st->excBuf[i] = 0;
			for( i = 0; i < QMF_ORDER; i++ )
				st->h0_mem[i] = st->h1_mem[i] = st->g0_mem[i] = st->g1_mem[i] = 0;
		}
		break;
	case SPEEX_GET_RELATIVE_QUALITY:
		(*(float*)ptr) = st->relative_quality;
		break;
	case SPEEX_GET_LOOKAHEAD:
		speex_encoder_ctl(st->st_low, SPEEX_GET_LOOKAHEAD, ptr);
		(*(int*)ptr) = 2 * (*(int*)ptr) + QMF_ORDER - 1;
		break;
	case SPEEX_GET_PI_GAIN:
		{
			int i;
			float *g = (float*)ptr;
			for( i = 0; i < st->nbSubframes; i++ )
				g[i] = st->pi_gain[i];
		}
		break;
	case SPEEX_GET_EXC:
		{
			int i;
			float *e = (float*)ptr;
			for( i = 0; i < st->full_frame_size; i++ )
				e[i] = 0;
			for( i = 0; i < st->frame_size; i++ )
				e[2 * i] = 2 * st->exc[i];
		}
		break;
	case SPEEX_GET_INNOV:
		{
			int i;
			float *e = (float*)ptr;
			for( i = 0; i < st->full_frame_size; i++ )
				e[i] = 0;
			for( i = 0; i < st->frame_size; i++ )
				e[2 * i] = 2 * st->exc[i];
		}
		break;
	default:
		speex_warning_int("Unknown nb_ctl request: ", request);
		return -1;
	}
	return 0;
}

/** exe 0x10928C20 */
int sb_decoder_ctl(void *state, int request, void *ptr)
{
	SBDecState *st;
	st = (SBDecState*)state;
	switch( request )
	{
	case SPEEX_SET_ENH:
		speex_decoder_ctl(st->st_low, request, ptr);
		st->lpc_enh_enabled = *((int*)ptr);
		break;
	case SPEEX_GET_FRAME_SIZE:
		(*(int*)ptr) = st->full_frame_size;
		break;
	case SPEEX_GET_LOW_MODE:
		speex_decoder_ctl(st->st_low, SPEEX_GET_LOW_MODE, ptr);
		break;
	case SPEEX_GET_BITRATE:
		speex_decoder_ctl(st->st_low, request, ptr);
		if( st->submodes[st->submodeID] )
			(*(int*)ptr) += st->sampling_rate * SUBMODE(bits_per_frame) / st->full_frame_size;
		else
			(*(int*)ptr) += st->sampling_rate * (SB_SUBMODE_BITS + 1) / st->full_frame_size;
		break;
	case SPEEX_SET_HANDLER:
		speex_decoder_ctl(st->st_low, SPEEX_SET_HANDLER, ptr);
		break;
	case SPEEX_SET_USER_HANDLER:
		speex_decoder_ctl(st->st_low, SPEEX_SET_USER_HANDLER, ptr);
		break;
	case SPEEX_SET_SAMPLING_RATE:
		{
			int tmp = (*(int*)ptr);
			st->sampling_rate = tmp;
			tmp >>= 1;
			speex_decoder_ctl(st->st_low, SPEEX_SET_SAMPLING_RATE, &tmp);
		}
		break;
	case SPEEX_GET_SAMPLING_RATE:
		(*(int*)ptr) = st->sampling_rate;
		break;
	case SPEEX_RESET_STATE:
		{
			int i;
			for( i = 0; i < 2 * st->lpcSize; i++ )
				st->mem_sp[i] = 0;
			for( i = 0; i < QMF_ORDER; i++ )
				st->h0_mem[i] = st->h1_mem[i] = st->g0_mem[i] = st->g1_mem[i] = 0;
		}
		break;
	case SPEEX_GET_PI_GAIN:
		{
			int i;
			float *g = (float*)ptr;
			for( i = 0; i < st->nbSubframes; i++ )
				g[i] = st->pi_gain[i];
		}
		break;
	case SPEEX_GET_EXC:
		{
			int i;
			float *e = (float*)ptr;
			for( i = 0; i < st->full_frame_size; i++ )
				e[i] = 0;
			for( i = 0; i < st->frame_size; i++ )
				e[2 * i] = 2 * st->exc[i];
		}
		break;
	case SPEEX_GET_INNOV:
		{
			int i;
			float *e = (float*)ptr;
			for( i = 0; i < st->full_frame_size; i++ )
				e[i] = 0;
			for( i = 0; i < st->frame_size; i++ )
				e[2 * i] = 2 * st->exc[i];
		}
		break;
	case SPEEX_GET_DTX_STATUS:
		speex_decoder_ctl(st->st_low, SPEEX_GET_DTX_STATUS, ptr);
		break;
	default:
		speex_warning_int("Unknown nb_ctl request: ", request);
		return -1;
	}
	return 0;
}

/** exe 0x10923650 */
int wb_mode_query(const void *mode, int request, void *ptr)
{
	const SpeexSBMode *m = (const SpeexSBMode*)mode;

	switch( request )
	{
	case SPEEX_MODE_FRAME_SIZE:
		*((int*)ptr) = 2 * m->frameSize;
		break;
	case SPEEX_SUBMODE_BITS_PER_FRAME:
		if( *((int*)ptr) == 0 )
			*((int*)ptr) = SB_SUBMODE_BITS + 1;
		else if( m->submodes[*((int*)ptr)] == NULL )
			*((int*)ptr) = -1;
		else
			*((int*)ptr) = m->submodes[*((int*)ptr)]->bits_per_frame;
		break;
	default:
		speex_warning_int("Unknown wb_mode_query request: ", request);
		return -1;
	}
	return 0;
}

}	// namespace HuxSpeex
