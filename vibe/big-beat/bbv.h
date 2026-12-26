/* SPDX-License-Identifier: GPL-3.0-only */
/* The Big Beat for VIBE FM: what every unit of the instrument is compiled with here. */
#ifndef BBV_H
#define BBV_H
#define BB_FX_FRAME_CLOCK 1 /* advance effects on audio time across host fragments */
#define BB_ROOM_FRAME_GLIDE 1   /* keep room motion independent of host block size */
#define BB_AUDITIONS 11        /* a whole kit can strike on one host timestamp */
/* Host storage fits the entire 24 KiB bank plus the active pattern and settings. */
#define BB_STORE_HOST_LIMIT (40u * 1024u)
#define BB_PATTERN_POOL 1      /* sixteen patterns a set, as the browser build has */
#endif
#define BB_AUDIO_IN 1
#define BB_STEMS 1             /* the sounds before the effects, taken for the drums' own outputs (outs.h) */
#define BB_STEMS_EACH 1        /* one channel a sound */
