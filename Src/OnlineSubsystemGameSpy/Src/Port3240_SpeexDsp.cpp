/*=============================================================================
	Port3240_SpeexDsp.cpp: Speex 1.0.4 support code as statically linked into the Huxley 3240 exe, reverse-ported
	from the exe (bits.c, misc.c, speex.c, speex_callbacks.c, filters.c, lpc.c, lsp.c, quant_lsp.c, vq.c, ltp.c,
	cb_search.c, vbr.c). Every function names its exe address. Statement order and the float/double mix follow the
	disassembly so the arithmetic matches the exe's x87 code as closely as a /arch:IA32 build allows.
=============================================================================*/

#include "OnlineSubsystemGameSpy.h"
#include "Port3240_Speex.h"

namespace HuxSpeex
{

/*-----------------------------------------------------------------------------
	misc.c
-----------------------------------------------------------------------------*/

/** exe 0x109238F0 */
void *speex_alloc(int size)
{
	return calloc(size, 1);
}

/** exe 0x10923910 */
void *speex_realloc(void *ptr, int size)
{
	return realloc(ptr, size);
}

/** exe 0x10923930 */
void speex_free(void *ptr)
{
	free(ptr);
}

/** exe 0x10923950 */
void *speex_move(void *dest, void *src, int n)
{
	return memmove(dest, src, n);
}

/** exe 0x10923970 (fprintf to stderr, then exit(1)) */
void speex_error(const char *str)
{
	fprintf(stderr, "Fatal error: %s\n", str);
	exit(1);
}

/** exe 0x109239A0 */
void speex_warning(const char *str)
{
	fprintf(stderr, "warning: %s\n", str);
}

/** exe 0x109239D0 */
void speex_warning_int(const char *str, int val)
{
	fprintf(stderr, "warning: %s %d\n", str, val);
}

/** exe 0x10923A00 */
void speex_rand_vec(float std, float *data, int len)
{
	for( int i = 0; i < len; i++ )
	{
		data[i] += (float)(3.0 * std * ((double)rand() / 32767.0 - 0.5));
	}
}

/** exe 0x10923A60 */
float speex_rand(float std)
{
	return (float)(3.0 * std * ((double)rand() / 32767.0 - 0.5));
}

/*-----------------------------------------------------------------------------
	bits.c
-----------------------------------------------------------------------------*/

/** exe 0x109228C0 */
void speex_bits_init(SpeexBits *bits)
{
	bits->bytes = (char*)speex_alloc(2000);
	bits->buf_size = 2000;
	for( int i = 0; i < bits->buf_size; i++ )
	{
		bits->bytes[i] = 0;
	}
	bits->nbBits = 0;
	bits->bytePtr = 0;
	bits->bitPtr = 0;
	bits->owner = 1;
	bits->overflow = 0;
}

/** exe 0x109229D0 */
void speex_bits_destroy(SpeexBits *bits)
{
	if( bits->owner )
	{
		speex_free(bits->bytes);
	}
}

/** exe 0x109229F0 */
void speex_bits_reset(SpeexBits *bits)
{
	for( int i = 0; i < bits->buf_size; i++ )
	{
		bits->bytes[i] = 0;
	}
	bits->nbBits = 0;
	bits->bytePtr = 0;
	bits->bitPtr = 0;
	bits->overflow = 0;
}

/** exe 0x10922A80 */
void speex_bits_read_from(SpeexBits *bits, char *bytes, int len)
{
	if( len > bits->buf_size )
	{
		speex_warning_int("Packet is larger than allocated buffer: ", len);
		if( bits->owner )
		{
			char *tmp = (char*)speex_realloc(bits->bytes, len);
			if( tmp )
			{
				bits->buf_size = len;
				bits->bytes = tmp;
			}
			else
			{
				len = bits->buf_size;
				speex_warning("Could not resize input buffer: truncating input");
			}
		}
		else
		{
			speex_warning("Do not own input buffer: truncating input");
			len = bits->buf_size;
		}
	}
	for( int i = 0; i < len; i++ )
	{
		bits->bytes[i] = bytes[i];
	}
	bits->nbBits = len << 3;
	bits->bytePtr = 0;
	bits->bitPtr = 0;
	bits->overflow = 0;
}

/** exe 0x10922C90 */
void speex_bits_flush(SpeexBits *bits)
{
	if( bits->bytePtr > 0 )
	{
		for( int i = bits->bytePtr; i < ((bits->nbBits + 7) >> 3); i++ )
		{
			bits->bytes[i - bits->bytePtr] = bits->bytes[i];
		}
	}
	bits->nbBits -= bits->bytePtr << 3;
	bits->bytePtr = 0;
}

/** exe 0x10922D10: inserts the terminator, copies out, and restores the write position */
int speex_bits_write(SpeexBits *bits, char *bytes, int max_len)
{
	const int bitPtr = bits->bitPtr;
	const int bytePtr = bits->bytePtr;
	const int nbBits = bits->nbBits;
	speex_bits_insert_terminator(bits);
	bits->bitPtr = bitPtr;
	bits->bytePtr = bytePtr;
	bits->nbBits = nbBits;

	if( max_len > ((bits->nbBits + 7) >> 3) )
	{
		max_len = ((bits->nbBits + 7) >> 3);
	}
	for( int i = 0; i < max_len; i++ )
	{
		bytes[i] = bits->bytes[i];
	}
	return max_len;
}

/** exe 0x10922E80 */
void speex_bits_pack(SpeexBits *bits, int data, int nbBits)
{
	unsigned int d = data;

	if( bits->bytePtr + ((nbBits + bits->bitPtr) >> 3) >= bits->buf_size )
	{
		speex_warning("Buffer too small to pack bits");
		if( bits->owner )
		{
			const int new_nchars = ((bits->buf_size + 5) * 3) >> 1;
			char *tmp = (char*)speex_realloc(bits->bytes, new_nchars);
			if( tmp )
			{
				for( int i = bits->buf_size; i < new_nchars; i++ )
				{
					tmp[i] = 0;
				}
				bits->buf_size = new_nchars;
				bits->bytes = tmp;
			}
			else
			{
				speex_warning("Could not resize input buffer: not packing");
				return;
			}
		}
		else
		{
			speex_warning("Do not own input buffer: not packing");
			return;
		}
	}

	while( nbBits )
	{
		const int bit = (d >> (nbBits - 1)) & 1;
		bits->bytes[bits->bytePtr] |= bit << (7 - bits->bitPtr);
		bits->bitPtr++;
		if( bits->bitPtr == 8 )
		{
			bits->bitPtr = 0;
			bits->bytePtr++;
		}
		bits->nbBits++;
		nbBits--;
	}
}

/** exe 0x10923050 */
unsigned int speex_bits_unpack_unsigned(SpeexBits *bits, int nbBits)
{
	unsigned int d = 0;
	if( (bits->bytePtr << 3) + bits->bitPtr + nbBits > bits->nbBits )
	{
		bits->overflow = 1;
	}
	if( bits->overflow )
	{
		return 0;
	}
	while( nbBits )
	{
		d <<= 1;
		d |= (bits->bytes[bits->bytePtr] >> (7 - bits->bitPtr)) & 1;
		bits->bitPtr++;
		if( bits->bitPtr == 8 )
		{
			bits->bitPtr = 0;
			bits->bytePtr++;
		}
		nbBits--;
	}
	return d;
}

/** exe 0x109231D0 */
unsigned int speex_bits_peek(SpeexBits *bits)
{
	if( (bits->bytePtr << 3) + bits->bitPtr + 1 > bits->nbBits )
	{
		bits->overflow = 1;
	}
	if( bits->overflow )
	{
		return 0;
	}
	return (bits->bytes[bits->bytePtr] >> (7 - bits->bitPtr)) & 1;
}

/** exe 0x10923230 */
void speex_bits_advance(SpeexBits *bits, int n)
{
	if( (bits->bytePtr << 3) + bits->bitPtr + n > bits->nbBits )
	{
		bits->overflow = 1;
	}
	if( bits->overflow )
	{
		return;
	}
	bits->bytePtr += n >> 3;
	bits->bitPtr += n & 7;
	if( bits->bitPtr > 7 )
	{
		bits->bitPtr -= 8;
		bits->bytePtr++;
	}
}

/** exe 0x109232C0 */
int speex_bits_remaining(SpeexBits *bits)
{
	if( bits->overflow )
	{
		return -1;
	}
	return bits->nbBits - ((bits->bytePtr << 3) + bits->bitPtr);
}

/** exe 0x10923310 */
void speex_bits_insert_terminator(SpeexBits *bits)
{
	if( bits->bitPtr < 7 )
	{
		speex_bits_pack(bits, 0, 1);
	}
	while( bits->bitPtr < 7 )
	{
		speex_bits_pack(bits, 1, 1);
	}
}

/*-----------------------------------------------------------------------------
	speex.c
-----------------------------------------------------------------------------*/

/** exe 0x10923350 */
void *speex_encoder_init(const SpeexMode *mode)
{
	return mode->enc_init(mode);
}

/** exe 0x10923370 */
void *speex_decoder_init(const SpeexMode *mode)
{
	return mode->dec_init(mode);
}

/** exe 0x10923390 */
void speex_encoder_destroy(void *state)
{
	(*((SpeexMode**)state))->enc_destroy(state);
}

/** exe 0x109233B0 */
int speex_encode(void *state, float *in, SpeexBits *bits)
{
	return (*((SpeexMode**)state))->enc(state, in, bits);
}

/** exe 0x10923460 */
void speex_decoder_destroy(void *state)
{
	(*((SpeexMode**)state))->dec_destroy(state);
}

/** exe 0x10923480 */
int speex_decode(void *state, SpeexBits *bits, float *out)
{
	return (*((SpeexMode**)state))->dec(state, bits, out);
}

/** exe 0x10923580 */
int speex_encoder_ctl(void *state, int request, void *ptr)
{
	return (*((SpeexMode**)state))->enc_ctl(state, request, ptr);
}

/** exe 0x109235A0 */
int speex_decoder_ctl(void *state, int request, void *ptr)
{
	return (*((SpeexMode**)state))->dec_ctl(state, request, ptr);
}

/** exe 0x109236E0 */
int speex_mode_query(const SpeexMode *mode, int request, void *ptr)
{
	return mode->query(mode->mode, request, ptr);
}

/*-----------------------------------------------------------------------------
	speex_callbacks.c
-----------------------------------------------------------------------------*/

/** exe 0x109342B0 */
int speex_inband_handler(SpeexBits *bits, SpeexCallback *callback_list, void *state)
{
	const int id = speex_bits_unpack_unsigned(bits, 4);
	SpeexCallback *callback = callback_list + id;

	if( callback->func )
	{
		return callback->func(bits, state, callback->data);
	}
	else
	{
		/* If callback is not registered, skip the right number of bits */
		int adv;
		if( id < 2 )
			adv = 1;
		else if( id < 8 )
			adv = 4;
		else if( id < 10 )
			adv = 8;
		else if( id < 12 )
			adv = 16;
		else if( id < 14 )
			adv = 32;
		else
			adv = 64;
		speex_bits_advance(bits, adv);
	}
	return 0;
}

/** exe 0x109344C0 */
int speex_default_user_handler(SpeexBits *bits, void *state, void *data)
{
	const int req_size = speex_bits_unpack_unsigned(bits, 4);
	speex_bits_advance(bits, 5 + 8 * req_size);
	return 0;
}

/*-----------------------------------------------------------------------------
	filters.c
-----------------------------------------------------------------------------*/

/** exe 0x10932690 */
void bw_lpc(float gamma, const float *lpc_in, float *lpc_out, int order)
{
	float tmp = 1.0f;
	for( int i = 0; i < order + 1; i++ )
	{
		lpc_out[i] = tmp * lpc_in[i];
		tmp *= gamma;
	}
}

/** exe 0x109326F0 */
void filter_mem2(const float *x, const float *num, const float *den, float *y, int N, int ord, float *mem)
{
	for( int i = 0; i < N; i++ )
	{
		const float xi = x[i];
		y[i] = num[0] * xi + mem[0];
		const float yi = y[i];
		for( int j = 0; j < ord - 1; j++ )
		{
			mem[j] = mem[j + 1] + num[j + 1] * xi - den[j + 1] * yi;
		}
		mem[ord - 1] = num[ord] * xi - den[ord] * yi;
	}
}

/** exe 0x109327F0 */
void iir_mem2(const float *x, const float *den, float *y, int N, int ord, float *mem)
{
	for( int i = 0; i < N; i++ )
	{
		y[i] = x[i] + mem[0];
		for( int j = 0; j < ord - 1; j++ )
		{
			mem[j] = mem[j + 1] - den[j + 1] * y[i];
		}
		mem[ord - 1] = -den[ord] * y[i];
	}
}

/** exe 0x109328C0 */
void fir_mem2(const float *x, const float *num, float *y, int N, int ord, float *mem)
{
	for( int i = 0; i < N; i++ )
	{
		const float xi = x[i];
		y[i] = num[0] * xi + mem[0];
		for( int j = 0; j < ord - 1; j++ )
		{
			mem[j] = mem[j + 1] + num[j + 1] * xi;
		}
		mem[ord - 1] = num[ord] * xi;
	}
}

/** exe 0x10932980 */
void syn_percep_zero(const float *xx, const float *ak, const float *awk1, const float *awk2, float *y, int N, int ord, char *stack)
{
	float *mem = SPX_PUSH(stack, ord, float);
	for( int i = 0; i < ord; i++ )
	{
		mem[i] = 0;
	}
	filter_mem2(xx, awk1, ak, y, N, ord, mem);
	for( int i = 0; i < ord; i++ )
	{
		mem[i] = 0;
	}
	iir_mem2(y, awk2, y, N, ord, mem);
}

/** exe 0x10932A60 */
void residue_percep_zero(const float *xx, const float *ak, const float *awk1, const float *awk2, float *y, int N, int ord, char *stack)
{
	float *mem = SPX_PUSH(stack, ord, float);
	for( int i = 0; i < ord; i++ )
	{
		mem[i] = 0;
	}
	filter_mem2(xx, ak, awk1, y, N, ord, mem);
	for( int i = 0; i < ord; i++ )
	{
		mem[i] = 0;
	}
	fir_mem2(y, awk2, y, N, ord, mem);
}

/** exe 0x10932B40 */
void qmf_decomp(const float *xx, const float *aa, float *y1, float *y2, int N, int M, float *mem, char *stack)
{
	float *a = SPX_PUSH(stack, M, float);
	float *x = SPX_PUSH(stack, N + M - 1, float);
	float *x2 = x + M - 1;
	const int M2 = M >> 1;
	for( int i = 0; i < M; i++ )
	{
		a[M - i - 1] = aa[i];
	}
	for( int i = 0; i < M - 1; i++ )
	{
		x[i] = mem[M - i - 2];
	}
	for( int i = 0; i < N; i++ )
	{
		x[i + M - 1] = xx[i];
	}
	for( int i = 0, k = 0; i < N; i += 2, k++ )
	{
		y1[k] = 0;
		y2[k] = 0;
		for( int j = 0; j < M2; j++ )
		{
			y1[k] += a[j] * (x[i + j] + x2[i - j]);
			y2[k] -= a[j] * (x[i + j] - x2[i - j]);
			j++;
			y1[k] += a[j] * (x[i + j] + x2[i - j]);
			y2[k] += a[j] * (x[i + j] - x2[i - j]);
		}
	}
	for( int i = 0; i < M - 1; i++ )
	{
		mem[i] = xx[N - i - 1];
	}
}

/** exe 0x10932E10 */
void fir_mem_up(const float *x, const float *a, float *y, int N, int M, float *mem, char *stack)
{
	float *xx = SPX_PUSH(stack, M + N - 1, float);

	for( int i = 0; i < N / 2; i++ )
	{
		xx[2 * i] = x[N / 2 - 1 - i];
	}
	for( int i = 0; i < M - 1; i += 2 )
	{
		xx[N + i] = mem[i + 1];
	}

	for( int i = 0; i < N; i += 4 )
	{
		float y0, y1, y2, y3;
		float x0;

		y0 = y1 = y2 = y3 = 0.f;
		x0 = xx[N - 4 - i];

		for( int j = 0; j < M; j += 4 )
		{
			float x1;
			float a0, a1;

			a0 = a[j];
			a1 = a[j + 1];
			x1 = xx[N - 2 + j - i];

			y0 += a0 * x1;
			y1 += a1 * x1;
			y2 += a0 * x0;
			y3 += a1 * x0;

			a0 = a[j + 2];
			a1 = a[j + 3];
			x0 = xx[N + j - i];

			y0 += a0 * x0;
			y1 += a1 * x0;
			y2 += a0 * x1;
			y3 += a1 * x1;
		}
		y[i] = y0;
		y[i + 1] = y1;
		y[i + 2] = y2;
		y[i + 3] = y3;
	}

	for( int i = 0; i < M - 1; i += 2 )
	{
		mem[i + 1] = xx[i];
	}
}

/** exe 0x109330E0 */
void comb_filter_mem_init(CombFilterMem *mem)
{
	mem->last_pitch = 0;
	mem->last_pitch_gain[0] = mem->last_pitch_gain[1] = mem->last_pitch_gain[2] = 0;
	mem->smooth_gain = 1;
}

/** exe 0x10933130 */
void comb_filter(float *exc, float *new_exc, float *ak, int p, int nsf, int pitch, float *pitch_gain, float comb_gain, CombFilterMem *mem)
{
	float exc_energy = 0, new_exc_energy = 0;
	float gain;
	float step;
	float fact;

	/* Compute excitation energy prior to enhancement */
	for( int i = 0; i < nsf; i++ )
	{
		exc_energy += exc[i] * exc[i];
	}

	/* Some gain adjustment if pitch is too high or if unvoiced */
	{
		const float g = (float)(.5 * fabs(pitch_gain[0] + pitch_gain[1] + pitch_gain[2] +
										 mem->last_pitch_gain[0] + mem->last_pitch_gain[1] + mem->last_pitch_gain[2]));
		if( g > 1.3 )
		{
			comb_gain = (float)(comb_gain * (1.3 / g));
		}
		if( g < .5 )
		{
			comb_gain *= 2.f * g;
		}
	}
	step = (float)(1.0 / nsf);
	fact = 0;
	/* Apply pitch comb-filter (filter out noise between pitch harmonics) */
	for( int i = 0; i < nsf; i++ )
	{
		fact += step;

		new_exc[i] = exc[i] + comb_gain * fact * (pitch_gain[0] * exc[i - pitch + 1] +
												  pitch_gain[1] * exc[i - pitch] +
												  pitch_gain[2] * exc[i - pitch - 1]) +
				 comb_gain * (1 - fact) * (mem->last_pitch_gain[0] * exc[i - mem->last_pitch + 1] +
										   mem->last_pitch_gain[1] * exc[i - mem->last_pitch] +
										   mem->last_pitch_gain[2] * exc[i - mem->last_pitch - 1]);
	}

	mem->last_pitch_gain[0] = pitch_gain[0];
	mem->last_pitch_gain[1] = pitch_gain[1];
	mem->last_pitch_gain[2] = pitch_gain[2];
	mem->last_pitch = pitch;

	/* Gain after enhancement */
	for( int i = 0; i < nsf; i++ )
	{
		new_exc_energy += new_exc[i] * new_exc[i];
	}

	/* Compute scaling factor and normalize energy */
	gain = (float)(sqrt(exc_energy) / sqrt(.1 + new_exc_energy));
	if( gain < .5 )
	{
		gain = .5;
	}
	if( gain > 1 )
	{
		gain = 1;
	}

	for( int i = 0; i < nsf; i++ )
	{
		mem->smooth_gain = (float)(.96 * mem->smooth_gain + .04 * gain);
		new_exc[i] *= mem->smooth_gain;
	}
}

/*-----------------------------------------------------------------------------
	lpc.c
-----------------------------------------------------------------------------*/

/** exe 0x10933CB0: Levinson-Durbin, returns the prediction error */
float wld(float *lpc, const float *ac, float *ref, int p)
{
	float r, error = ac[0];

	if( ac[0] == 0 )
	{
		for( int i = 0; i < p; i++ )
		{
			ref[i] = 0;
		}
		return 0;
	}

	for( int i = 0; i < p; i++ )
	{
		/* Sum up this iteration's reflection coefficient. */
		float rr = -ac[i + 1];
		for( int j = 0; j < i; j++ )
		{
			rr = rr - lpc[j] * ac[i - j];
		}
		ref[i] = r = rr / error;

		/* Update LPC coefficients and total error. */
		lpc[i] = r;
		int j;
		for( j = 0; j < i / 2; j++ )
		{
			const float tmp = lpc[j];
			lpc[j] += r * lpc[i - 1 - j];
			lpc[i - 1 - j] += r * tmp;
		}
		if( i % 2 )
		{
			lpc[j] += lpc[j] * r;
		}

		error = (float)(error * (1.0 - r * r));
	}
	return error;
}

/** exe 0x10933EA0 */
void _spx_autocorr(const float *x, float *ac, int lag, int n)
{
	while( lag-- )
	{
		float d = 0;
		for( int i = lag; i < n; i++ )
		{
			d += x[i] * x[i - lag];
		}
		ac[lag] = d;
	}
}

/*-----------------------------------------------------------------------------
	lsp.c
-----------------------------------------------------------------------------*/

/** exe 0x10933870 */
static float cheb_poly_eva(float *coef, float x, int m, char *stack)
{
	const int m2 = m >> 1;
	float *T = SPX_PUSH(stack, m2 + 1, float);	// the exe aligns the stack without reserving (the array is used in place)
	T[0] = 1;
	T[1] = x;

	float sum = coef[m2] + coef[m2 - 1] * x;
	const float x2 = (float)(2.0 * x);
	for( int i = 2; i <= m2; i++ )
	{
		T[i] = x2 * T[i - 1] - T[i - 2];
		sum += coef[m2 - i] * T[i];
	}
	return sum;
}

/** exe 0x10933470 */
int lpc_to_lsp(float *a, int lpcrdr, float *freq, int nb, float delta, char *stack)
{
	float temp_xr, xl, xr, xm = 0;
	float psuml, psumr, psumm, temp_psumr;
	int k, m;
	int flag;
	float *Q;
	float *P;
	float *px;
	float *qx;
	float *p;
	float *q;
	float *pt;
	int roots = 0;
	m = lpcrdr / 2;

	Q = SPX_PUSH(stack, (m + 1), float);
	P = SPX_PUSH(stack, (m + 1), float);

	px = P;
	qx = Q;
	p = px;
	q = qx;
	*px++ = 1.0;
	*qx++ = 1.0;
	for( int i = 1; i <= m; i++ )
	{
		*px++ = a[i] + a[lpcrdr + 1 - i] - *p++;
		*qx++ = a[i] - a[lpcrdr + 1 - i] + *q++;
	}
	px = P;
	qx = Q;
	for( int i = 0; i < m; i++ )
	{
		*px = 2 * *px;
		*qx = 2 * *qx;
		px++;
		qx++;
	}
	px = P;
	qx = Q;

	xr = 0;
	xl = 1.0;

	for( int j = 0; j < lpcrdr; j++ )
	{
		if( j % 2 )
			pt = qx;
		else
			pt = px;

		psuml = cheb_poly_eva(pt, xl, lpcrdr, stack);
		flag = 1;
		while( flag && (xr >= -1.0) )
		{
			float dd;
			dd = (float)(delta * (1.0 - .9 * xl * xl));
			if( fabs(psuml) < .2 )
				dd *= .5;

			xr = xl - dd;
			psumr = cheb_poly_eva(pt, xr, lpcrdr, stack);
			temp_psumr = psumr;
			temp_xr = xr;

			if( (psumr * psuml) < 0.0 )
			{
				roots++;

				psumm = psuml;
				for( k = 0; k <= nb; k++ )
				{
					xm = (float)((xl + xr) / 2);
					psumm = cheb_poly_eva(pt, xm, lpcrdr, stack);
					if( psumm * psuml > 0. )
					{
						psuml = psumm;
						xl = xm;
					}
					else
					{
						psumr = psumm;
						xr = xm;
					}
				}

				freq[j] = xm;
				xl = xm;
				flag = 0;
			}
			else
			{
				psuml = temp_psumr;
				xl = temp_xr;
			}
		}
	}
	return roots;
}

/** exe 0x10933970 */
void lsp_to_lpc(float *freq, float *ak, int lpcrdr, char *stack)
{
	int i, j;
	float xout1, xout2, xin1, xin2;
	float *Wp;
	float *pw, *n1, *n2, *n3, *n4 = NULL;
	const int m = lpcrdr / 2;

	Wp = SPX_PUSH(stack, 4 * m + 2, float);
	pw = Wp;

	for( i = 0; i <= 4 * m + 1; i++ )
	{
		*pw++ = 0.0;
	}

	pw = Wp;
	xin1 = 1.0;
	xin2 = 1.0;

	for( j = 0; j <= lpcrdr; j++ )
	{
		int i2 = 0;
		for( i = 0; i < m; i++, i2 += 2 )
		{
			n1 = pw + (i * 4);
			n2 = n1 + 1;
			n3 = n2 + 1;
			n4 = n3 + 1;
			xout1 = xin1 - 2 * (freq[i2]) * *n1 + *n2;
			xout2 = xin2 - 2 * (freq[i2 + 1]) * *n3 + *n4;
			*n2 = *n1;
			*n4 = *n3;
			*n1 = xin1;
			*n3 = xin2;
			xin1 = xout1;
			xin2 = xout2;
		}
		xout1 = xin1 + *(n4 + 1);
		xout2 = xin2 - *(n4 + 2);
		ak[j] = (float)((xout1 + xout2) * 0.5);
		*(n4 + 1) = xin1;
		*(n4 + 2) = xin2;

		xin1 = 0.0;
		xin2 = 0.0;
	}
}

/** exe 0x10933BB0 */
void lsp_enforce_margin(float *lsp, int len, float margin)
{
	if( lsp[0] < margin )
	{
		lsp[0] = margin;
	}
	if( lsp[len - 1] > SPX_M_PI - margin )
	{
		lsp[len - 1] = (float)(SPX_M_PI - margin);
	}
	for( int i = 1; i < len - 1; i++ )
	{
		if( lsp[i] < lsp[i - 1] + margin )
		{
			lsp[i] = lsp[i - 1] + margin;
		}
		if( lsp[i] > lsp[i + 1] - margin )
		{
			lsp[i] = (float)(.5 * (lsp[i] + lsp[i + 1] - margin));
		}
	}
}

/*-----------------------------------------------------------------------------
	quant_lsp.c
-----------------------------------------------------------------------------*/

/** exe 0x10929420 */
static int lsp_quant(float *x, const signed char *cdbk, int nbVec, int nbDim)
{
	float dist, tmp;
	float best_dist = 0;
	int best_id = 0;
	const signed char *ptr = cdbk;
	for( int i = 0; i < nbVec; i++ )
	{
		dist = 0;
		for( int j = 0; j < nbDim; j++ )
		{
			tmp = (x[j] - *ptr++);
			dist += tmp * tmp;
		}
		if( dist < best_dist || i == 0 )
		{
			best_dist = dist;
			best_id = i;
		}
	}

	for( int j = 0; j < nbDim; j++ )
	{
		x[j] -= cdbk[best_id * nbDim + j];
	}

	return best_id;
}

/** exe 0x10929540 */
static int lsp_weight_quant(float *x, float *weight, const signed char *cdbk, int nbVec, int nbDim)
{
	float dist, tmp;
	float best_dist = 0;
	int best_id = 0;
	const signed char *ptr = cdbk;
	for( int i = 0; i < nbVec; i++ )
	{
		dist = 0;
		for( int j = 0; j < nbDim; j++ )
		{
			tmp = (x[j] - *ptr++);
			dist += weight[j] * tmp * tmp;
		}
		if( dist < best_dist || i == 0 )
		{
			best_dist = dist;
			best_id = i;
		}
	}

	for( int j = 0; j < nbDim; j++ )
	{
		x[j] -= cdbk[best_id * nbDim + j];
	}
	return best_id;
}

/** quant_lsp.c compute_quant_weights (inlined in the exe's quantisers 0x10929050 / 0x10929880) */
static void compute_quant_weights(float *qlsp, float *quant_weight, int order)
{
	quant_weight[0] = 1 / (qlsp[1] - qlsp[0]);
	quant_weight[order - 1] = 1 / (qlsp[order - 1] - qlsp[order - 2]);
	for( int i = 1; i < order - 1; i++ )
	{
		const float tmp1 = (float)(1 / ((.15 + qlsp[i] - qlsp[i - 1]) * (.15 + qlsp[i] - qlsp[i - 1])));
		const float tmp2 = (float)(1 / ((.15 + qlsp[i + 1] - qlsp[i]) * (.15 + qlsp[i + 1] - qlsp[i])));
		quant_weight[i] = tmp1 > tmp2 ? tmp1 : tmp2;
	}
}

/** exe 0x10929050 */
void lsp_quant_nb(float *lsp, float *qlsp, int order, SpeexBits *bits)
{
	int id;
	float quant_weight[10];

	for( int i = 0; i < order; i++ )
	{
		qlsp[i] = lsp[i];
	}

	compute_quant_weights(qlsp, quant_weight, order);

	for( int i = 0; i < order; i++ )
	{
		qlsp[i] = (float)(qlsp[i] - (.25 * i + .25));
	}

	for( int i = 0; i < order; i++ )
	{
		qlsp[i] *= 256;
	}

	id = lsp_quant(qlsp, cdbk_nb, 64, order);
	speex_bits_pack(bits, id, 6);

	for( int i = 0; i < order; i++ )
	{
		qlsp[i] *= 2;
	}

	id = lsp_weight_quant(qlsp, quant_weight, cdbk_nb_low1, 64, 5);
	speex_bits_pack(bits, id, 6);

	for( int i = 0; i < 5; i++ )
	{
		qlsp[i] *= 2;
	}

	id = lsp_weight_quant(qlsp, quant_weight, cdbk_nb_low2, 64, 5);
	speex_bits_pack(bits, id, 6);

	id = lsp_weight_quant(qlsp + 5, quant_weight + 5, cdbk_nb_high1, 64, 5);
	speex_bits_pack(bits, id, 6);

	for( int i = 5; i < 10; i++ )
	{
		qlsp[i] *= 2;
	}

	id = lsp_weight_quant(qlsp + 5, quant_weight + 5, cdbk_nb_high2, 64, 5);
	speex_bits_pack(bits, id, 6);

	for( int i = 0; i < order; i++ )
	{
		qlsp[i] = (float)(qlsp[i] * .00097656);
	}

	for( int i = 0; i < order; i++ )
	{
		qlsp[i] = lsp[i] - qlsp[i];
	}
}

/** exe 0x10929670 */
void lsp_unquant_nb(float *lsp, int order, SpeexBits *bits)
{
	int id;
	for( int i = 0; i < order; i++ )
	{
		lsp[i] = (float)(.25 * i + .25);
	}

	id = speex_bits_unpack_unsigned(bits, 6);
	for( int i = 0; i < 10; i++ )
	{
		lsp[i] = (float)(lsp[i] + .0039062 * cdbk_nb[id * 10 + i]);
	}

	id = speex_bits_unpack_unsigned(bits, 6);
	for( int i = 0; i < 5; i++ )
	{
		lsp[i] = (float)(lsp[i] + .0019531 * cdbk_nb_low1[id * 5 + i]);
	}

	id = speex_bits_unpack_unsigned(bits, 6);
	for( int i = 0; i < 5; i++ )
	{
		lsp[i] = (float)(lsp[i] + .00097656 * cdbk_nb_low2[id * 5 + i]);
	}

	id = speex_bits_unpack_unsigned(bits, 6);
	for( int i = 0; i < 5; i++ )
	{
		lsp[i + 5] = (float)(lsp[i + 5] + .0019531 * cdbk_nb_high1[id * 5 + i]);
	}

	id = speex_bits_unpack_unsigned(bits, 6);
	for( int i = 0; i < 5; i++ )
	{
		lsp[i + 5] = (float)(lsp[i + 5] + .00097656 * cdbk_nb_high2[id * 5 + i]);
	}
}

/** exe 0x10929880 */
void lsp_quant_lbr(float *lsp, float *qlsp, int order, SpeexBits *bits)
{
	int id;
	float quant_weight[10];

	for( int i = 0; i < order; i++ )
	{
		qlsp[i] = lsp[i];
	}

	compute_quant_weights(qlsp, quant_weight, order);

	for( int i = 0; i < order; i++ )
	{
		qlsp[i] = (float)(qlsp[i] - (.25 * i + .25));
	}
	for( int i = 0; i < order; i++ )
	{
		qlsp[i] *= 256;
	}

	id = lsp_quant(qlsp, cdbk_nb, 64, order);
	speex_bits_pack(bits, id, 6);

	for( int i = 0; i < order; i++ )
	{
		qlsp[i] *= 2;
	}

	id = lsp_weight_quant(qlsp, quant_weight, cdbk_nb_low1, 64, 5);
	speex_bits_pack(bits, id, 6);

	id = lsp_weight_quant(qlsp + 5, quant_weight + 5, cdbk_nb_high1, 64, 5);
	speex_bits_pack(bits, id, 6);

	for( int i = 0; i < order; i++ )
	{
		qlsp[i] = (float)(qlsp[i] * .0019531);
	}

	for( int i = 0; i < order; i++ )
	{
		qlsp[i] = lsp[i] - qlsp[i];
	}
}

/** exe 0x10929B80 */
void lsp_unquant_lbr(float *lsp, int order, SpeexBits *bits)
{
	int id;
	for( int i = 0; i < order; i++ )
	{
		lsp[i] = (float)(.25 * i + .25);
	}

	id = speex_bits_unpack_unsigned(bits, 6);
	for( int i = 0; i < 10; i++ )
	{
		lsp[i] = (float)(lsp[i] + .0039062 * cdbk_nb[id * 10 + i]);
	}

	id = speex_bits_unpack_unsigned(bits, 6);
	for( int i = 0; i < 5; i++ )
	{
		lsp[i] = (float)(lsp[i] + .0019531 * cdbk_nb_low1[id * 5 + i]);
	}

	id = speex_bits_unpack_unsigned(bits, 6);
	for( int i = 0; i < 5; i++ )
	{
		lsp[i + 5] = (float)(lsp[i + 5] + .0019531 * cdbk_nb_high1[id * 5 + i]);
	}
}

/** exe 0x10929CD0 */
void lsp_quant_high(float *lsp, float *qlsp, int order, SpeexBits *bits)
{
	int id;
	float quant_weight[10];

	for( int i = 0; i < order; i++ )
	{
		qlsp[i] = lsp[i];
	}
	quant_weight[0] = 1 / (qlsp[1] - qlsp[0]);
	quant_weight[order - 1] = 1 / (qlsp[order - 1] - qlsp[order - 2]);
	for( int i = 1; i < order - 1; i++ )
	{
		const float tmp1 = 1 / (qlsp[i] - qlsp[i - 1]);
		const float tmp2 = 1 / (qlsp[i + 1] - qlsp[i]);
		quant_weight[i] = tmp1 > tmp2 ? tmp1 : tmp2;
	}

	for( int i = 0; i < order; i++ )
	{
		qlsp[i] = (float)(qlsp[i] - (.3125 * i + .75));
	}
	for( int i = 0; i < order; i++ )
	{
		qlsp[i] *= 256;
	}

	id = lsp_quant(qlsp, high_lsp_cdbk, 64, order);
	speex_bits_pack(bits, id, 6);

	for( int i = 0; i < order; i++ )
	{
		qlsp[i] *= 2;
	}

	id = lsp_weight_quant(qlsp, quant_weight, high_lsp_cdbk2, 64, order);
	speex_bits_pack(bits, id, 6);

	for( int i = 0; i < order; i++ )
	{
		qlsp[i] = (float)(qlsp[i] * .0019531);
	}

	for( int i = 0; i < order; i++ )
	{
		qlsp[i] = lsp[i] - qlsp[i];
	}
}

/** exe 0x10929F80 */
void lsp_unquant_high(float *lsp, int order, SpeexBits *bits)
{
	int id;
	for( int i = 0; i < order; i++ )
	{
		lsp[i] = (float)(.3125 * i + .75);
	}

	id = speex_bits_unpack_unsigned(bits, 6);
	for( int i = 0; i < order; i++ )
	{
		lsp[i] = (float)(lsp[i] + .0039062 * high_lsp_cdbk[id * order + i]);
	}

	id = speex_bits_unpack_unsigned(bits, 6);
	for( int i = 0; i < order; i++ )
	{
		lsp[i] = (float)(lsp[i] + .0019531 * high_lsp_cdbk2[id * order + i]);
	}
}

/*-----------------------------------------------------------------------------
	vq.c
-----------------------------------------------------------------------------*/

/** exe 0x10933F20 */
int vq_index(float *in, const float *codebook, int len, int entries)
{
	float min_dist = 0;
	int best_index = 0;
	for( int i = 0; i < entries; i++ )
	{
		float dist = 0;
		for( int j = 0; j < len; j++ )
		{
			const float tmp = in[j] - *codebook++;
			dist += tmp * tmp;
		}
		if( i == 0 || dist < min_dist )
		{
			min_dist = dist;
			best_index = i;
		}
	}
	return best_index;
}

/** exe 0x10933FF0 */
void vq_nbest(float *in, const float *codebook, int len, int entries, float *E, int N, int *nbest, float *best_dist)
{
	int used = 0;
	for( int i = 0; i < entries; i++ )
	{
		float dist = (float)(.5 * E[i]);
		for( int j = 0; j < len; j++ )
		{
			dist -= in[j] * *codebook++;
		}
		if( i < N || dist < best_dist[N - 1] )
		{
			int k;
			for( k = N - 1; (k >= 1) && (k > used || dist < best_dist[k - 1]); k-- )
			{
				best_dist[k] = best_dist[k - 1];
				nbest[k] = nbest[k - 1];
			}
			best_dist[k] = dist;
			nbest[k] = i;
			used++;
		}
	}
}

/** exe 0x10934120 */
void vq_nbest_sign(float *in, const float *codebook, int len, int entries, float *E, int N, int *nbest, float *best_dist)
{
	int used = 0;
	for( int i = 0; i < entries; i++ )
	{
		float dist = 0;
		for( int j = 0; j < len; j++ )
		{
			dist -= in[j] * *codebook++;
		}
		int sign;
		if( dist > 0 )
		{
			sign = 1;
			dist = -dist;
		}
		else
		{
			sign = 0;
		}
		dist = (float)(dist + .5 * E[i]);
		if( i < N || dist < best_dist[N - 1] )
		{
			int k;
			for( k = N - 1; (k >= 1) && (k > used || dist < best_dist[k - 1]); k-- )
			{
				best_dist[k] = best_dist[k - 1];
				nbest[k] = nbest[k - 1];
			}
			best_dist[k] = dist;
			nbest[k] = i;
			used++;
			if( sign )
			{
				nbest[k] += entries;
			}
		}
	}
}

/*-----------------------------------------------------------------------------
	ltp.c
-----------------------------------------------------------------------------*/

/** exe 0x109314F0 */
static float inner_prod(const float *x, const float *y, int len)
{
	float sum1 = 0, sum2 = 0, sum3 = 0, sum4 = 0;
	for( int i = 0; i < len; )
	{
		sum1 += x[i] * y[i];
		sum2 += x[i + 1] * y[i + 1];
		sum3 += x[i + 2] * y[i + 2];
		sum4 += x[i + 3] * y[i + 3];
		i += 4;
	}
	return sum1 + sum2 + sum3 + sum4;
}

/** exe 0x10931070 */
void open_loop_nbest_pitch(float *sw, int start, int end, int len, int *pitch, float *gain, int N, char *stack)
{
	int i, j, k;
	float *best_score;
	float e0;
	float *corr, *energy;
	float *score;

	best_score = SPX_PUSH(stack, N, float);
	corr = SPX_PUSH(stack, end - start + 1, float);
	energy = SPX_PUSH(stack, end - start + 2, float);
	score = SPX_PUSH(stack, end - start + 1, float);
	for( i = 0; i < N; i++ )
	{
		best_score[i] = -1;
		gain[i] = 0;
		pitch[i] = start;
	}

	energy[0] = inner_prod(sw - start, sw - start, len);
	e0 = inner_prod(sw, sw, len);
	for( i = start; i <= end; i++ )
	{
		/* Update energy for next pitch */
		energy[i - start + 1] = energy[i - start] + sw[-i - 1] * sw[-i - 1] - sw[-i + len - 1] * sw[-i + len - 1];
		if( energy[i - start + 1] < 1 )
		{
			energy[i - start + 1] = 1;
		}
	}
	for( i = start; i <= end; i++ )
	{
		corr[i - start] = 0;
		score[i - start] = 0;
	}

	for( i = start; i <= end; i++ )
	{
		/* Compute correlation */
		corr[i - start] = inner_prod(sw, sw - i, len);
		score[i - start] = corr[i - start] * corr[i - start] / (energy[i - start] + 1);
	}
	for( i = start; i <= end; i++ )
	{
		if( score[i - start] > best_score[N - 1] )
		{
			float g1, g;
			g1 = corr[i - start] / (energy[i - start] + 10);
			g = (float)sqrt(g1 * corr[i - start] / (e0 + 10));
			if( g > g1 )
				g = g1;
			if( g < 0 )
				g = 0;
			for( j = 0; j < N; j++ )
			{
				if( score[i - start] > best_score[j] )
				{
					for( k = N - 1; k > j; k-- )
					{
						best_score[k] = best_score[k - 1];
						pitch[k] = pitch[k - 1];
						gain[k] = gain[k - 1];
					}
					best_score[j] = score[i - start];
					pitch[j] = i;
					gain[j] = g;
					break;
				}
			}
		}
	}
}

/** exe 0x109315F0 */
static float pitch_gain_search_3tap(float target[], float ak[], float awk1[], float awk2[], float exc[], const void *par,
									int pitch, int p, int nsf, SpeexBits *bits, char *stack, float *exc2, float *r,
									int *cdbk_index)
{
	int i, j;
	float *tmp, *tmp2;
	float *x[3];
	float *e[3];
	float corr[3];
	float A[3][3];
	float gain[3];
	int gain_cdbk_size;
	const signed char *gain_cdbk;
	float err1, err2;

	const ltp_params *params = (const ltp_params*)par;
	gain_cdbk_size = 1 << params->gain_bits;
	gain_cdbk = params->gain_cdbk;
	tmp = SPX_PUSH(stack, 3 * nsf, float);
	tmp2 = SPX_PUSH(stack, 3 * nsf, float);

	x[0] = tmp;
	x[1] = tmp + nsf;
	x[2] = tmp + 2 * nsf;

	e[0] = tmp2;
	e[1] = tmp2 + nsf;
	e[2] = tmp2 + 2 * nsf;

	for( i = 2; i >= 0; i-- )
	{
		const int pp = pitch + 1 - i;
		for( j = 0; j < nsf; j++ )
		{
			if( j - pp < 0 )
				e[i][j] = exc2[j - pp];
			else if( j - pp - pitch < 0 )
				e[i][j] = exc2[j - pp - pitch];
			else
				e[i][j] = 0;
		}

		if( i == 2 )
		{
			syn_percep_zero(e[i], ak, awk1, awk2, x[i], nsf, p, stack);
		}
		else
		{
			for( j = 0; j < nsf - 1; j++ )
				x[i][j + 1] = x[i + 1][j];
			x[i][0] = 0;
			for( j = 0; j < nsf; j++ )
				x[i][j] += e[i][0] * r[j];
		}
	}

	for( i = 0; i < 3; i++ )
		corr[i] = inner_prod(x[i], target, nsf);

	for( i = 0; i < 3; i++ )
		for( j = 0; j <= i; j++ )
			A[i][j] = A[j][i] = inner_prod(x[i], x[j], nsf);

	{
		float C[9];
		const signed char *ptr = gain_cdbk;
		int best_cdbk = 0;
		float best_sum = 0;
		C[0] = corr[2];
		C[1] = corr[1];
		C[2] = corr[0];
		C[3] = A[1][2];
		C[4] = A[0][1];
		C[5] = A[0][2];
		C[6] = A[2][2];
		C[7] = A[1][1];
		C[8] = A[0][0];

		for( i = 0; i < gain_cdbk_size; i++ )
		{
			float sum = 0;
			float g0, g1, g2;
			ptr = gain_cdbk + 3 * i;
			g0 = (float)(0.015625 * ptr[0] + .5);
			g1 = (float)(0.015625 * ptr[1] + .5);
			g2 = (float)(0.015625 * ptr[2] + .5);

			sum += C[0] * g0;
			sum += C[1] * g1;
			sum += C[2] * g2;
			sum -= C[3] * g0 * g1;
			sum -= C[4] * g2 * g1;
			sum -= C[5] * g2 * g0;
			sum = (float)(sum - .5 * C[6] * g0 * g0);
			sum = (float)(sum - .5 * C[7] * g1 * g1);
			sum = (float)(sum - .5 * C[8] * g2 * g2);

			if( sum > best_sum || i == 0 )
			{
				best_sum = sum;
				best_cdbk = i;
			}
		}
		gain[0] = (float)(0.015625 * gain_cdbk[best_cdbk * 3] + .5);
		gain[1] = (float)(0.015625 * gain_cdbk[best_cdbk * 3 + 1] + .5);
		gain[2] = (float)(0.015625 * gain_cdbk[best_cdbk * 3 + 2] + .5);

		*cdbk_index = best_cdbk;
	}

	for( i = 0; i < nsf; i++ )
		exc[i] = gain[0] * e[2][i] + gain[1] * e[1][i] + gain[2] * e[0][i];

	err1 = 0;
	err2 = 0;
	for( i = 0; i < nsf; i++ )
		err1 += target[i] * target[i];
	for( i = 0; i < nsf; i++ )
		err2 += (target[i] - gain[2] * x[0][i] - gain[1] * x[1][i] - gain[0] * x[2][i])
			  * (target[i] - gain[2] * x[0][i] - gain[1] * x[1][i] - gain[0] * x[2][i]);

	return err2;
}

/** exe 0x10931E60 */
int pitch_search_3tap(float target[], float *sw, float ak[], float awk1[], float awk2[], float exc[], const void *par,
					  int start, int end, float pitch_coef, int p, int nsf, SpeexBits *bits, char *stack,
					  float *exc2, float *r, int complexity)
{
	int i, j;
	int cdbk_index, pitch = 0, best_gain_index = 0;
	float *best_exc;
	int best_pitch = 0;
	float err, best_err = -1;
	int N;
	const ltp_params *params;
	int *nbest;
	float *gains;

	N = complexity;
	if( N > 10 )
		N = 10;

	nbest = SPX_PUSH(stack, N, int);
	gains = SPX_PUSH(stack, N, float);
	params = (const ltp_params*)par;

	if( N == 0 || end < start )
	{
		speex_bits_pack(bits, 0, params->pitch_bits);
		speex_bits_pack(bits, 0, params->gain_bits);
		for( i = 0; i < nsf; i++ )
			exc[i] = 0;
		return start;
	}

	best_exc = SPX_PUSH(stack, nsf, float);

	if( N > end - start + 1 )
		N = end - start + 1;
	open_loop_nbest_pitch(sw, start, end, nsf, nbest, gains, N, stack);
	for( i = 0; i < N; i++ )
	{
		pitch = nbest[i];
		for( j = 0; j < nsf; j++ )
			exc[j] = 0;
		err = pitch_gain_search_3tap(target, ak, awk1, awk2, exc, par, pitch, p, nsf, bits, stack, exc2, r, &cdbk_index);
		if( err < best_err || best_err < 0 )
		{
			for( j = 0; j < nsf; j++ )
				best_exc[j] = exc[j];
			best_err = err;
			best_pitch = pitch;
			best_gain_index = cdbk_index;
		}
	}

	speex_bits_pack(bits, best_pitch - start, params->pitch_bits);
	speex_bits_pack(bits, best_gain_index, params->gain_bits);
	for( i = 0; i < nsf; i++ )
		exc[i] = best_exc[i];

	return pitch;	// the exe returns the last candidate tried (1.0.4 behaviour), not best_pitch
}

/** exe 0x10932140 */
void pitch_unquant_3tap(float exc[], int start, int end, float pitch_coef, const void *par, int nsf, int *pitch_val,
						float *gain_val, SpeexBits *bits, char *stack, int count_lost, int subframe_offset,
						float last_pitch_gain)
{
	int i;
	int pitch;
	int gain_index;
	float gain[3];
	const signed char *gain_cdbk;
	const ltp_params *params;
	params = (const ltp_params*)par;
	gain_cdbk = params->gain_cdbk;

	pitch = speex_bits_unpack_unsigned(bits, params->pitch_bits);
	pitch += start;
	gain_index = speex_bits_unpack_unsigned(bits, params->gain_bits);
	gain[0] = (float)(0.015625 * gain_cdbk[gain_index * 3] + .5);
	gain[1] = (float)(0.015625 * gain_cdbk[gain_index * 3 + 1] + .5);
	gain[2] = (float)(0.015625 * gain_cdbk[gain_index * 3 + 2] + .5);

	if( count_lost && pitch > subframe_offset )
	{
		float gain_sum;
		float tmp = count_lost < 4 ? last_pitch_gain : (float)(0.4 * last_pitch_gain);
		if( tmp > .95 )
			tmp = .95f;
		gain_sum = (float)fabs(gain[1]);
		if( gain[0] > 0 )
			gain_sum += gain[0];
		else
			gain_sum = (float)(gain_sum - .5 * gain[0]);
		if( gain[2] > 0 )
			gain_sum += gain[2];
		else
			gain_sum = (float)(gain_sum - .5 * gain[2]);
		if( gain_sum > tmp )
		{
			const float fact = tmp / gain_sum;
			for( i = 0; i < 3; i++ )
				gain[i] *= fact;
		}
	}

	*pitch_val = pitch;
	gain_val[0] = gain[0];
	gain_val[1] = gain[1];
	gain_val[2] = gain[2];

	{
		float *e[3];
		float *tmp2;
		tmp2 = SPX_PUSH(stack, 3 * nsf, float);
		e[0] = tmp2;
		e[1] = tmp2 + nsf;
		e[2] = tmp2 + 2 * nsf;

		for( i = 0; i < 3; i++ )
		{
			int j;
			int tmp1, tmp3;
			const int pp = pitch + 1 - i;
			tmp1 = nsf;
			if( tmp1 > pp )
				tmp1 = pp;
			for( j = 0; j < tmp1; j++ )
				e[i][j] = exc[j - pp];
			tmp3 = nsf;
			if( tmp3 > pp + pitch )
				tmp3 = pp + pitch;
			for( j = tmp1; j < tmp3; j++ )
				e[i][j] = exc[j - pp - pitch];
			for( j = tmp3; j < nsf; j++ )
				e[i][j] = 0;
		}

		for( i = 0; i < nsf; i++ )
			exc[i] = (float)(gain[0] * e[2][i] + 1e-15 + gain[1] * e[1][i] + gain[2] * e[0][i]);
	}
}

/** exe 0x10932580 */
int forced_pitch_quant(float target[], float *sw, float ak[], float awk1[], float awk2[], float exc[], const void *par,
					   int start, int end, float pitch_coef, int p, int nsf, SpeexBits *bits, char *stack,
					   float *exc2, float *r, int complexity)
{
	if( pitch_coef > .99 )
		pitch_coef = .99f;
	for( int i = 0; i < nsf; i++ )
	{
		exc[i] = exc[i - start] * pitch_coef;
	}
	return start;
}

/** exe 0x109325F0 */
void forced_pitch_unquant(float exc[], int start, int end, float pitch_coef, const void *par, int nsf, int *pitch_val,
						  float *gain_val, SpeexBits *bits, char *stack, int count_lost, int subframe_offset,
						  float last_pitch_gain)
{
	if( pitch_coef > .99 )
		pitch_coef = .99f;
	for( int i = 0; i < nsf; i++ )
	{
		exc[i] = exc[i - start] * pitch_coef;
	}
	*pitch_val = start;
	gain_val[0] = gain_val[2] = 0;
	gain_val[1] = pitch_coef;
}

/*-----------------------------------------------------------------------------
	cb_search.c
-----------------------------------------------------------------------------*/

/** exe 0x1092FFC0 */
void split_cb_search_shape_sign(float target[], float ak[], float awk1[], float awk2[], const void *par, int p, int nsf,
								float *exc, float *r, SpeexBits *bits, char *stack, int complexity)
{
	int i, j, k, m, n, q;
	float *resp;
	float *t, *e, *E, *r2;
	float *tmp;
	float *ndist, *odist;
	int *itmp;
	float **ot, **nt;
	int **nind, **oind;
	int *ind;
	const signed char *shape_cb;
	int shape_cb_size, subvect_size, nb_subvect;
	const split_cb_params *params;
	int N = 2;
	int *best_index;
	float *best_dist;
	int have_sign;
	N = complexity;
	if( N > 10 )
		N = 10;

	ot = SPX_PUSH(stack, N, float*);
	nt = SPX_PUSH(stack, N, float*);
	oind = SPX_PUSH(stack, N, int*);
	nind = SPX_PUSH(stack, N, int*);

	params = (const split_cb_params*)par;
	subvect_size = params->subvect_size;
	nb_subvect = params->nb_subvect;
	shape_cb_size = 1 << params->shape_bits;
	shape_cb = params->shape_cb;
	have_sign = params->have_sign;
	resp = SPX_PUSH(stack, shape_cb_size * subvect_size, float);
	t = SPX_PUSH(stack, nsf, float);
	e = SPX_PUSH(stack, nsf, float);
	r2 = SPX_PUSH(stack, nsf, float);
	E = SPX_PUSH(stack, shape_cb_size, float);
	ind = SPX_PUSH(stack, nb_subvect, int);

	tmp = SPX_PUSH(stack, 2 * N * nsf, float);
	for( i = 0; i < N; i++ )
	{
		ot[i] = tmp;
		tmp += nsf;
		nt[i] = tmp;
		tmp += nsf;
	}

	best_index = SPX_PUSH(stack, N, int);
	best_dist = SPX_PUSH(stack, N, float);
	ndist = SPX_PUSH(stack, N, float);
	odist = SPX_PUSH(stack, N, float);

	itmp = SPX_PUSH(stack, 2 * N * nb_subvect, int);
	for( i = 0; i < N; i++ )
	{
		nind[i] = itmp;
		itmp += nb_subvect;
		oind[i] = itmp;
		itmp += nb_subvect;
		for( j = 0; j < nb_subvect; j++ )
			nind[i][j] = oind[i][j] = -1;
	}

	for( j = 0; j < N; j++ )
		for( i = 0; i < nsf; i++ )
			ot[j][i] = target[i];

	for( i = 0; i < nsf; i++ )
		t[i] = target[i];

	/* Pre-compute codewords response and energy */
	for( i = 0; i < shape_cb_size; i++ )
	{
		float *res;
		const signed char *shape;

		res = resp + i * subvect_size;
		shape = shape_cb + i * subvect_size;
		/* Compute codeword response using convolution with impulse response */
		for( j = 0; j < subvect_size; j++ )
		{
			res[j] = 0;
			for( k = 0; k <= j; k++ )
				res[j] = (float)(res[j] + 0.03125 * shape[k] * r[j - k]);
		}
		/* Compute codeword energy */
		E[i] = 0;
		for( j = 0; j < subvect_size; j++ )
			E[i] += res[j] * res[j];
	}

	for( j = 0; j < N; j++ )
		odist[j] = 0;
	/*For all subvectors*/
	for( i = 0; i < nb_subvect; i++ )
	{
		/*"erase" nbest list*/
		for( j = 0; j < N; j++ )
			ndist[j] = -1;

		/*For all n-bests of previous subvector*/
		for( j = 0; j < N; j++ )
		{
			float *x = ot[j] + subvect_size * i;
			/*Find new n-best based on previous n-best j*/
			if( have_sign )
				vq_nbest_sign(x, resp, subvect_size, shape_cb_size, E, N, best_index, best_dist);
			else
				vq_nbest(x, resp, subvect_size, shape_cb_size, E, N, best_index, best_dist);

			/*For all new n-bests*/
			for( k = 0; k < N; k++ )
			{
				float *ct;
				float err = 0;
				ct = ot[j];
				/*update target*/

				/*previous target*/
				for( m = i * subvect_size; m < (i + 1) * subvect_size; m++ )
					t[m] = ct[m];

				/* New code: update only enough of the target to calculate error*/
				{
					int rind;
					float *res;
					float sign = 1;
					rind = best_index[k];
					if( rind >= shape_cb_size )
					{
						sign = -1;
						rind -= shape_cb_size;
					}
					res = resp + rind * subvect_size;
					if( sign > 0 )
						for( m = 0; m < subvect_size; m++ )
							t[subvect_size * i + m] -= res[m];
					else
						for( m = 0; m < subvect_size; m++ )
							t[subvect_size * i + m] += res[m];
				}

				/*compute error (distance)*/
				err = odist[j];
				for( m = i * subvect_size; m < (i + 1) * subvect_size; m++ )
					err += t[m] * t[m];
				/*update n-best list*/
				if( err < ndist[N - 1] || ndist[N - 1] < -.5 )
				{
					/*previous target (we don't care what happened before*/
					for( m = (i + 1) * subvect_size; m < nsf; m++ )
						t[m] = ct[m];
					/* New code: update the rest of the target only if it's worth it */
					for( m = 0; m < subvect_size; m++ )
					{
						float g;
						int rind;
						float sign = 1;
						rind = best_index[k];
						if( rind >= shape_cb_size )
						{
							sign = -1;
							rind -= shape_cb_size;
						}

						g = (float)(sign * 0.03125 * shape_cb[rind * subvect_size + m]);
						q = subvect_size - m;
						for( n = subvect_size * (i + 1); n < nsf; n++, q++ )
							t[n] -= g * r[q];
					}

					for( m = 0; m < N; m++ )
					{
						if( err < ndist[m] || ndist[m] < -.5 )
						{
							for( n = N - 1; n > m; n-- )
							{
								for( q = (i + 1) * subvect_size; q < nsf; q++ )
									nt[n][q] = nt[n - 1][q];
								for( q = 0; q < nb_subvect; q++ )
									nind[n][q] = nind[n - 1][q];
								ndist[n] = ndist[n - 1];
							}
							for( q = (i + 1) * subvect_size; q < nsf; q++ )
								nt[m][q] = t[q];
							for( q = 0; q < nb_subvect; q++ )
								nind[m][q] = oind[j][q];
							nind[m][i] = best_index[k];
							ndist[m] = err;
							break;
						}
					}
				}
			}
			if( i == 0 )
				break;
		}

		/*update old-new data*/
		/* just swap pointers instead of a long copy */
		{
			float **tmp2;
			tmp2 = ot;
			ot = nt;
			nt = tmp2;
		}
		for( j = 0; j < N; j++ )
			for( m = 0; m < nb_subvect; m++ )
				oind[j][m] = nind[j][m];
		for( j = 0; j < N; j++ )
			odist[j] = ndist[j];
	}

	/*save indices*/
	for( i = 0; i < nb_subvect; i++ )
	{
		ind[i] = nind[0][i];
		speex_bits_pack(bits, ind[i], params->shape_bits + have_sign);
	}

	/* Put everything back together */
	for( i = 0; i < nb_subvect; i++ )
	{
		int rind;
		float sign = 1;
		rind = ind[i];
		if( rind >= shape_cb_size )
		{
			sign = -1;
			rind -= shape_cb_size;
		}

		for( j = 0; j < subvect_size; j++ )
			e[subvect_size * i + j] = (float)(sign * 0.03125 * shape_cb[rind * subvect_size + j]);
	}
	/* Update excitation */
	for( j = 0; j < nsf; j++ )
		exc[j] += e[j];

	/* Update target */
	syn_percep_zero(e, ak, awk1, awk2, r2, nsf, p, stack);
	for( j = 0; j < nsf; j++ )
		target[j] -= r2[j];
}

/** exe 0x10930DD0 */
void split_cb_shape_sign_unquant(float *exc, const void *par, int nsf, SpeexBits *bits, char *stack)
{
	int i, j;
	int *ind, *signs;
	const signed char *shape_cb;
	int subvect_size, nb_subvect;
	const split_cb_params *params;
	int have_sign;

	params = (const split_cb_params*)par;
	subvect_size = params->subvect_size;
	nb_subvect = params->nb_subvect;
	shape_cb = params->shape_cb;
	have_sign = params->have_sign;

	ind = SPX_PUSH(stack, nb_subvect, int);
	signs = SPX_PUSH(stack, nb_subvect, int);

	/* Decode codewords and gains */
	for( i = 0; i < nb_subvect; i++ )
	{
		if( have_sign )
			signs[i] = speex_bits_unpack_unsigned(bits, 1);
		else
			signs[i] = 0;
		ind[i] = speex_bits_unpack_unsigned(bits, params->shape_bits);
	}
	/* Compute decoded excitation */
	for( i = 0; i < nb_subvect; i++ )
	{
		float s = 1;
		if( signs[i] )
			s = -1;
		for( j = 0; j < subvect_size; j++ )
			exc[subvect_size * i + j] = (float)(exc[subvect_size * i + j] + s * 0.03125 * shape_cb[ind[i] * subvect_size + j]);
	}
}

/** exe 0x10930F80 */
void noise_codebook_quant(float target[], float ak[], float awk1[], float awk2[], const void *par, int p, int nsf,
						  float *exc, float *r, SpeexBits *bits, char *stack, int complexity)
{
	float *tmp = SPX_PUSH(stack, nsf, float);
	residue_percep_zero(target, ak, awk1, awk2, tmp, nsf, p, stack);

	for( int i = 0; i < nsf; i++ )
		exc[i] += tmp[i];
	for( int i = 0; i < nsf; i++ )
		target[i] = 0;
}

/** exe 0x10931050 */
void noise_codebook_unquant(float *exc, const void *par, int nsf, SpeexBits *bits, char *stack)
{
	speex_rand_vec(1, exc, nsf);
}

/*-----------------------------------------------------------------------------
	vbr.c
-----------------------------------------------------------------------------*/

#define VBR_MIN_ENERGY 6000
#define VBR_NOISE_POW .3f

/** exe 0x10923AC0 */
void vbr_init(VBRState *vbr)
{
	vbr->average_energy = 0;
	vbr->last_energy = 1;
	vbr->accum_sum = 0;
	vbr->energy_alpha = .1f;
	vbr->soft_pitch = 0;
	vbr->last_pitch_coef = 0;
	vbr->last_quality = 0;

	vbr->noise_accum = (float)(.05 * pow(VBR_MIN_ENERGY, VBR_NOISE_POW));
	vbr->noise_accum_count = .05f;
	vbr->noise_level = vbr->noise_accum / vbr->noise_accum_count;
	vbr->consec_noise = 0;

	for( int i = 0; i < VBR_MEMORY_SIZE; i++ )
	{
		vbr->last_log_energy[i] = (float)log(VBR_MIN_ENERGY);
	}
}

/** exe 0x10923BD0 */
float vbr_analysis(VBRState *vbr, float *sig, int len, int pitch, float pitch_coef)
{
	int i;
	float ener = 0, ener1 = 0, ener2 = 0;
	float qual = 7;
	float log_energy;
	float non_st = 0;
	float voicing;
	float pow_ener;

	for( i = 0; i < len >> 1; i++ )
		ener1 += sig[i] * sig[i];

	for( i = len >> 1; i < len; i++ )
		ener2 += sig[i] * sig[i];
	ener = ener1 + ener2;

	log_energy = (float)log(ener + VBR_MIN_ENERGY);
	for( i = 0; i < VBR_MEMORY_SIZE; i++ )
		non_st += (log_energy - vbr->last_log_energy[i]) * (log_energy - vbr->last_log_energy[i]);
	non_st = non_st / (30 * VBR_MEMORY_SIZE);
	if( non_st > 1 )
		non_st = 1;

	voicing = (float)(3 * (pitch_coef - .4) * fabs(pitch_coef - .4));
	vbr->average_energy = (1 - vbr->energy_alpha) * vbr->average_energy + vbr->energy_alpha * ener;
	vbr->noise_level = vbr->noise_accum / vbr->noise_accum_count;
	pow_ener = (float)pow(ener, VBR_NOISE_POW);
	if( vbr->noise_accum_count < .06 && ener > VBR_MIN_ENERGY )
		vbr->noise_accum = (float)(.05 * pow_ener);

	if( (voicing < .3 && non_st < .2 && pow_ener < 1.2 * vbr->noise_level)
	 || (voicing < .3 && non_st < .05 && pow_ener < 1.5 * vbr->noise_level)
	 || (voicing < .4 && non_st < .05 && pow_ener < 1.2 * vbr->noise_level)
	 || (voicing < 0 && non_st < .05) )
	{
		float tmp;
		vbr->consec_noise++;
		if( pow_ener > 3 * vbr->noise_level )
			tmp = 3 * vbr->noise_level;
		else
			tmp = pow_ener;
		if( vbr->consec_noise >= 4 )
		{
			vbr->noise_accum = (float)(.95 * vbr->noise_accum + .05 * tmp);
			vbr->noise_accum_count = (float)(.95 * vbr->noise_accum_count + .05);
		}
	}
	else
	{
		vbr->consec_noise = 0;
	}

	if( pow_ener < vbr->noise_level && ener > VBR_MIN_ENERGY )
	{
		vbr->noise_accum = (float)(.95 * vbr->noise_accum + .05 * pow_ener);
		vbr->noise_accum_count = (float)(.95 * vbr->noise_accum_count + .05);
	}

	/* Checking for very low absolute energy */
	if( ener < 30000 )
	{
		qual = (float)(qual - .7);
		if( ener < 10000 )
			qual = (float)(qual - .7);
		if( ener < 3000 )
			qual = (float)(qual - .7);
	}
	else
	{
		float short_diff, long_diff;
		short_diff = (float)log((ener + 1) / (1 + vbr->last_energy));
		long_diff = (float)log((ener + 1) / (1 + vbr->average_energy));

		if( long_diff < -5 )
			long_diff = -5;
		if( long_diff > 2 )
			long_diff = 2;

		if( long_diff > 0 )
			qual = (float)(qual + .6 * long_diff);
		if( long_diff < 0 )
			qual = (float)(qual + .5 * long_diff);
		if( short_diff > 0 )
		{
			if( short_diff > 5 )
				short_diff = 5;
			qual = (float)(qual + .5 * short_diff);
		}
		/* Checking for energy increases */
		if( ener2 > 1.6 * ener1 )
			qual = (float)(qual + .5);
	}
	vbr->last_energy = ener;
	vbr->soft_pitch = (float)(.6 * vbr->soft_pitch + .4 * pitch_coef);
	qual = (float)(qual + 2.2 * ((pitch_coef - .4) + (vbr->soft_pitch - .4)));

	if( qual < vbr->last_quality )
		qual = (float)(qual * .5 + vbr->last_quality * .5);
	if( qual < 4 )
		qual = 4;
	if( qual > 10 )
		qual = 10;

	if( vbr->consec_noise >= 3 )
		qual = 4;

	if( vbr->consec_noise )
		qual = (float)(qual - 1.0 * (log(3.0 + vbr->consec_noise) - log(3.0)));
	if( qual < 0 )
		qual = 0;

	if( ener < 60000 )
	{
		if( vbr->consec_noise > 2 )
			qual = (float)(qual - 0.5 * (log(3.0 + vbr->consec_noise) - log(3.0)));
		if( ener < 10000 && vbr->consec_noise > 2 )
			qual = (float)(qual - 0.5 * (log(3.0 + vbr->consec_noise) - log(3.0)));
		if( qual < 0 )
			qual = 0;
		qual = (float)(qual + .3 * log(ener / 60000.0));
	}
	if( qual < -1 )
		qual = -1;

	vbr->last_pitch_coef = pitch_coef;
	vbr->last_quality = qual;

	for( i = VBR_MEMORY_SIZE - 1; i > 0; i-- )
		vbr->last_log_energy[i] = vbr->last_log_energy[i - 1];
	vbr->last_log_energy[0] = log_energy;

	return qual;
}

/** exe 0x10924390 */
void vbr_destroy(VBRState *vbr)
{
}

}	// namespace HuxSpeex
