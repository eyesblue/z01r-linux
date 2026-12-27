// SPDX-License-Identifier: GPL-2.0
#include <linux/kernel.h>
#include <linux/delay.h>
#include <linux/slab.h>
#include <linux/string.h>
#include <linux/crc32.h>
#include <linux/ctype.h>
/*
 * Copyright (C) 2014-2020 NXP Semiconductors, All Rights Reserved.
 * Copyright 2020 GOODIX
 */

#include "tfa_container.h"
#include "tfa98xx_tfafieldnames.h"
#include "tfa_dsp_fw.h"

/* defines */
#define MODULE_BIQUADFILTERBANK 2
#define BIQUAD_COEFF_SIZE 6


/* TfaProfileList.length counts the name as well, list[] holds one less */
static int tfa_cnt_prof_nitems(const struct TfaProfileList *prof)
{
	return prof->length - 1;
}

/*
 * The CRC only shows that the file arrived as it was written, not that it is
 * well formed: the parser follows the offsets and lengths stored in the file
 * without looking at them again. Check them all once, when the file is loaded,
 * so that a damaged or hand made container is refused instead of sending the
 * parser out of bounds.
 */
static bool tfa_cnt_span_ok(const struct TfaContainer *cont, u32 offset,
			    u32 len)
{
	return offset <= cont->size && len <= cont->size - offset;
}

/* the string behind a dscString descriptor ends inside the file */
static bool tfa_cnt_string_ok(const struct TfaContainer *cont,
			      const struct TfaDescPtr *dsc)
{
	if (dsc->type != dscString)
		return true; /* tfaContGetString() does not follow it */

	return dsc->offset < cont->size &&
	       memchr((const u8 *)cont + dsc->offset, '\0',
		      cont->size - dsc->offset);
}

/*
 * A volume step file holds, for each step, a count of register pairs (4 bytes
 * each), a count of messages and then per message a type, a 24 bit length and
 * the payload: length bytes for the info type 3, length 3 byte words for the
 * rest. Messages are copied into objects of tfa->cachep, PAGE_SIZE each.
 */
static bool tfa_cnt_vstep_ok(const struct TfaHeader *hdr)
{
	const struct TfaVolumeStepMax2File *vp = (const void *)hdr;
	const u8 *p = vp->vstepsBin;
	const u8 *end = (const u8 *)hdr + hdr->size;
	int i, j, nr;
	u32 len;

	for (i = 0; i < vp->NrOfVsteps; i++) {
		/* both counts and the registers between them */
		if (end - p < 1 || end - p < 2 + p[0] * 4)
			return false;
		p += 1 + p[0] * 4;
		nr = *p++;

		for (j = 0; j < nr; j++) {
			if (end - p < 4)
				return false;
			len = p[1] << 16 | p[2] << 8 | p[3];
			if (p[0] != 3) {
				/* the command id is the first word */
				if (len == 0 || len > PAGE_SIZE / 3)
					return false;
				len *= 3;
			}
			if (len > end - p - 4)
				return false;
			p += 4 + len;
		}
	}

	return true;
}

/* TfaFileDsc: name, length, then a file that starts with a TfaHeader */
static bool tfa_cnt_file_ok(const struct TfaContainer *cont,
			    const struct TfaDescPtr *dsc)
{
	const struct TfaFileDsc *file;
	const struct TfaHeader *hdr;
	u32 offset = dsc->offset;
	u32 min = sizeof(*hdr);

	if (!tfa_cnt_span_ok(cont, offset, sizeof(*file)))
		return false;

	file = (const struct TfaFileDsc *)((const u8 *)cont + offset);
	if (file->size < sizeof(*hdr) ||
	    !tfa_cnt_span_ok(cont, offset + sizeof(*file), file->size))
		return false;

	hdr = (const struct TfaHeader *)file->data;

	/* tfa_cnt_get_patch_version() reads the last 3 bytes of a patch */
	if (dsc->type == dscPatch)
		min += 3;

	/* what tfaContWriteFile() takes for granted for each file type */
	switch (hdr->id) {
	case volstepHdr:
		min = max_t(u32, min, sizeof(struct TfaVolumeStepMax2File));
		break;
	case speakerHdr:
		min = max_t(u32, min, sizeof(struct TfaSpkHeader) +
					      sizeof(struct TfaFWVer));
		break;
	case equalizerHdr:
		min = max_t(u32, min, sizeof(struct TfaEqualizerFile));
		break;
	case drcHdr:
		if (hdr->version[0] == TFA_DR3_VERSION)
			min = max_t(u32, min, sizeof(struct TfaDrcFile2));
		else /* two blocks of 381 bytes */
			min = max_t(u32, min,
				    sizeof(struct TfaDrcFile) + 2 * 381);
		break;
	default:
		break;
	}

	if (hdr->size < min || hdr->size > file->size)
		return false;

	/* a DR3 payload is copied into an object of tfa->cachep */
	if (hdr->id == drcHdr && hdr->version[0] == TFA_DR3_VERSION &&
	    hdr->size - sizeof(struct TfaDrcFile2) > PAGE_SIZE)
		return false;

	return hdr->id != volstepHdr || tfa_cnt_vstep_ok(hdr);
}

/* a list entry and whatever it points at */
static bool tfa_cnt_item_ok(const struct TfaContainer *cont,
			    const struct TfaDescPtr *dsc)
{
	u32 offset = dsc->offset;
	const u8 *data = (const u8 *)cont + offset;
	u32 len;

	switch (dsc->type) {
	case dscBitfield:
		len = sizeof(struct TfaBitfield);
		break;
	case dscRegister:
		len = sizeof(struct TfaRegpatch);
		break;
	case dscString:
		return tfa_cnt_string_ok(cont, dsc);
	case dscFile:
	case dscPatch:
		return tfa_cnt_file_ok(cont, dsc);
	case dscMode:
		len = sizeof(struct TfaUseCase);
		break;
	case dscFeatures:
		len = sizeof(struct TfaFeatures);
		break;
	case dscFilter:
		len = sizeof(union TfaContBiquad);
		break;
	case dscCfMem:
		/* TfaDspMem: type, address, size in words, words */
		if (!tfa_cnt_span_ok(cont, offset, sizeof(struct TfaDspMem)))
			return false;
		len = sizeof(struct TfaDspMem) +
		      ((const struct TfaDspMem *)data)->size * sizeof(int);
		break;
	case dscCmd:
		/* 16 bit length, then a command starting with a 3 byte id */
		if (!tfa_cnt_span_ok(cont, offset, 2))
			return false;
		len = 2 + max(data[0] | data[1] << 8, 3);
		break;
	case dscSetInputSelect:
	case dscSetOutputSelect:
	case dscSetProgramConfig:
	case dscSetLagW:
	case dscSetGains:
	case dscSetvBatFactors:
	case dscSetSensesCal:
	case dscSetSensesDelay:
	case dscSetMBDrc:
	case dscSetFwkUseCase:
	case dscSetVddpConfig:
		/*
		 * TfaMsg: size in words, command id, words. The words go
		 * into buffers of MEMTRACK_MAX_WORDS.
		 */
		if (!tfa_cnt_span_ok(cont, offset, 4) ||
		    data[0] > MEMTRACK_MAX_WORDS)
			return false;
		len = 4 + data[0] * sizeof(int);
		break;
	default:
		return true; /* the offset of other types is not followed */
	}

	return tfa_cnt_span_ok(cont, offset, len);
}

static bool tfa_cnt_prof_ok(const struct TfaContainer *cont, u32 offset)
{
	const struct TfaProfileList *prof;
	int i;

	if (!tfa_cnt_span_ok(cont, offset, sizeof(*prof)))
		return false;

	prof = (const struct TfaProfileList *)((const u8 *)cont + offset);
	/* length counts the name too, so it is at least 1 */
	if (prof->length == 0 ||
	    !tfa_cnt_span_ok(cont, offset + sizeof(*prof),
			     tfa_cnt_prof_nitems(prof) * sizeof(prof->list[0])) ||
	    !tfa_cnt_string_ok(cont, &prof->name))
		return false;

	for (i = 0; i < tfa_cnt_prof_nitems(prof); i++)
		if (!tfa_cnt_item_ok(cont, &prof->list[i]))
			return false;

	return true;
}

static bool tfa_cnt_dev_ok(const struct TfaContainer *cont, u32 offset)
{
	const struct TfaDeviceList *dev;
	int i, nprof = 0;

	if (!tfa_cnt_span_ok(cont, offset, sizeof(*dev)))
		return false;

	dev = (const struct TfaDeviceList *)((const u8 *)cont + offset);
	if (!tfa_cnt_span_ok(cont, offset + sizeof(*dev),
			     dev->length * sizeof(dev->list[0])) ||
	    !tfa_cnt_string_ok(cont, &dev->name))
		return false;

	for (i = 0; i < dev->length; i++) {
		if (dev->list[i].type == dscProfile) {
			/* profile numbers index prof_vsteps[] */
			if (++nprof > TFACONT_MAXPROFS ||
			    !tfa_cnt_prof_ok(cont, dev->list[i].offset))
				return false;
		} else if (!tfa_cnt_item_ok(cont, &dev->list[i])) {
			return false;
		}
	}

	return true;
}

static bool tfa_cnt_layout_ok(const struct TfaContainer *cont)
{
	int i;

	/* the device lists come first in the index table */
	if (!tfa_cnt_span_ok(cont, offsetof(struct TfaContainer, index),
			     cont->ndev * sizeof(cont->index[0])))
		return false;

	for (i = 0; i < cont->ndev; i++)
		if (cont->index[i].type != dscDevice ||
		    !tfa_cnt_dev_ok(cont, cont->index[i].offset))
			return false;

	return true;
}

/*
 * check the container file
 */
enum tfa_error tfa_load_cnt(void *cnt, int length)
{
	struct TfaContainer *cntbuf = (struct TfaContainer *)cnt;

	/* The header is read below, so the file must at least hold one */
	if (length < (int)sizeof(*cntbuf) || length > TFA_MAX_CNT_LENGTH) {
		pr_err("incorrect length\n");
		return tfa_error_container;
	}

	if (HDR(cntbuf->id[0], cntbuf->id[1]) == 0) {
		pr_err("header is 0\n");
		return tfa_error_container;
	}

	if ((HDR(cntbuf->id[0], cntbuf->id[1])) != paramsHdr) {
		pr_err("wrong header type: 0x%02x 0x%02x\n", cntbuf->id[0],
		       cntbuf->id[1]);
		return tfa_error_container;
	}

	/*
	 * size counts the whole file, header included. The CRC is run over it,
	 * so it may neither end inside the header nor past the data we have.
	 */
	if (cntbuf->size < sizeof(*cntbuf) || cntbuf->size > (u32)length) {
		pr_err("data size %u does not fit the %d byte file\n",
		       cntbuf->size, length);
		return tfa_error_container;
	}

	/* check CRC */
	if (tfaContCrcCheckContainer(cntbuf)) {
		pr_err("CRC error\n");
		return tfa_error_container;
	}

	/* check sub version level */
	if ((cntbuf->subversion[1] != TFA_PM_SUBVERSION) &&
	    (cntbuf->subversion[0] != '0')) {
		pr_err("container sub-version not supported: %c%c\n",
		       cntbuf->subversion[0], cntbuf->subversion[1]);
		return tfa_error_container;
	}

	if (!tfa_cnt_layout_ok(cntbuf)) {
		pr_err("offset or length out of bounds in container\n");
		return tfa_error_container;
	}

	return tfa_error_ok;
}

/*
 * Dump the contents of the file header
 */
void tfaContShowHeader(struct TfaHeader *hdr)
{
	char _id[2];

	pr_debug("File header\n");

	_id[1] = hdr->id >> 8;
	_id[0] = hdr->id & 0xff;
	pr_debug("\tid:%.2s version:%.2s subversion:%.2s\n", _id, hdr->version,
		 hdr->subversion);
	pr_debug("\tsize:%d CRC:0x%08x\n", hdr->size, hdr->CRC);
	pr_debug("\tcustomer:%.8s application:%.8s type:%.8s\n", hdr->customer,
		 hdr->application, hdr->type);
}

/*
 * return device list dsc from index
 */
struct TfaDeviceList *tfaContGetDevList(struct TfaContainer *cont, int dev_idx)
{
	uint8_t *base = (uint8_t *)cont;

	if (cont == NULL)
		return NULL;

	if ((dev_idx < 0) || (dev_idx >= cont->ndev))
		return NULL;

	if (cont->index[dev_idx].type != dscDevice)
		return NULL;

	base += cont->index[dev_idx].offset;
	return (struct TfaDeviceList *)base;
}

/*
 * get the Nth profile for the Nth device
 */
struct TfaProfileList *tfaContGetDevProfList(struct TfaContainer *cont, int devIdx,
					int profIdx)
{
	struct TfaDeviceList *dev;
	int idx, hit;
	uint8_t *base = (uint8_t *)cont;

	dev = tfaContGetDevList(cont, devIdx);
	if (dev) {
		for (idx = 0, hit = 0; idx < dev->length; idx++) {
			if (dev->list[idx].type == dscProfile) {
				if (profIdx == hit++)
					return (struct TfaProfileList
							*)(dev->list[idx].offset +
							   base);
			}
		}
	}

	return NULL;
}

/*
 * get the number of profiles for the Nth device
 */
int tfa_cnt_get_dev_nprof(struct tfa_device *tfa)
{
	struct TfaDeviceList *dev;
	int idx, nprof = 0;

	if (tfa->cnt == NULL)
		return 0;

	if ((tfa->dev_idx < 0) || (tfa->dev_idx >= tfa->cnt->ndev))
		return 0;

	dev = tfaContGetDevList(tfa->cnt, tfa->dev_idx);
	if (dev) {
		for (idx = 0; idx < dev->length; idx++) {
			if (dev->list[idx].type == dscProfile) {
				nprof++;
			}
		}
	}

	return nprof;
}

/*
 * get the Nth lifedata for the Nth device
 */
struct TfaLiveDataList *tfaContGetDevLiveDataList(struct TfaContainer *cont, int devIdx,
					     int lifeDataIdx)
{
	struct TfaDeviceList *dev;
	int idx, hit;
	uint8_t *base = (uint8_t *)cont;

	dev = tfaContGetDevList(cont, devIdx);
	if (dev) {
		for (idx = 0, hit = 0; idx < dev->length; idx++) {
			if (dev->list[idx].type == dscLiveData) {
				if (lifeDataIdx == hit++)
					return (struct TfaLiveDataList
							*)(dev->list[idx].offset +
							   base);
			}
		}
	}

	return NULL;
}

/*
 * Get the max volume step associated with Nth profile for the Nth device
 */
int tfacont_get_max_vstep(struct tfa_device *tfa, int prof_idx)
{
	struct TfaVolumeStep2File *vp;
	struct TfaVolumeStepMax2File *vp3;
	int vstep_count = 0;

	vp = (struct TfaVolumeStep2File *)tfacont_getfiledata(tfa, prof_idx,
							 volstepHdr);
	if (vp == NULL)
		return 0;
	/* check the header type to load different NrOfVStep appropriately */
	/* this is actually tfa2, so re-read the buffer*/
	vp3 = (struct TfaVolumeStepMax2File *)tfacont_getfiledata(tfa, prof_idx,
								  volstepHdr);
	if (vp3) {
		vstep_count = vp3->NrOfVsteps;
	}
	return vstep_count;
}

/**
 * Get the file contents associated with the device or profile
 * Search within the device tree, if not found, search within the profile
 * tree. There can only be one type of file within profile or device.
	*/
struct TfaFileDsc *tfacont_getfiledata(struct tfa_device *tfa, int prof_idx,
				  enum TfaHeaderType type)
{
	struct TfaDeviceList *dev;
	struct TfaProfileList *prof;
	struct TfaFileDsc *file;
	struct TfaHeader *hdr;
	unsigned int i;

	if (tfa->cnt == NULL) {
		pr_err("invalid pointer to container file\n");
		return NULL;
	}

	dev = tfaContGetDevList(tfa->cnt, tfa->dev_idx);
	if (dev == NULL) {
		pr_err("invalid pointer to container file device list\n");
		return NULL;
	}

	/* process the device list until a file type is encountered */
	for (i = 0; i < dev->length; i++) {
		if (dev->list[i].type == dscFile) {
			file = (struct TfaFileDsc *)(dev->list[i].offset +
						(uint8_t *)tfa->cnt);
			if (file != NULL) {
				hdr = (struct TfaHeader *)file->data;
				/* check for file type */
				if (hdr->id == type) {
					return (struct TfaFileDsc *)&file->data;
				}
			}
		}
	}

	/* File not found in device tree.
	 * So, look in the profile list until the file type is encountered
	 */
	prof = tfaContGetDevProfList(tfa->cnt, tfa->dev_idx, prof_idx);
	if (prof == NULL) {
		pr_err("invalid pointer to container file profile list\n");
		return NULL;
	}

	for (i = 0; i < tfa_cnt_prof_nitems(prof); i++) {
		if (prof->list[i].type == dscFile) {
			file = (struct TfaFileDsc *)(prof->list[i].offset +
						(uint8_t *)tfa->cnt);
			if (file != NULL) {
				hdr = (struct TfaHeader *)file->data;
				if (hdr != NULL) {
					/* check for file type */
					if (hdr->id == type) {
						return (struct TfaFileDsc *)&file
							->data;
					}
				}
			}
		}
	}

	if (tfa->verbose)
		pr_debug("%s: no file found of type %d\n", __func__, type);

	return NULL;
}

static struct TfaVolumeStepMessageInfo *
tfaContGetmsgInfoFromReg(struct TfaVolumeStepRegisterInfo *regInfo)
{
	char *p = (char *)regInfo;

	p += sizeof(regInfo->NrOfRegisters) +
	     (regInfo->NrOfRegisters * sizeof(uint32_t));
	return (struct TfaVolumeStepMessageInfo *)p;
}

static int tfaContGetmsgLen(struct TfaVolumeStepMessageInfo *msgInfo)
{
	return (msgInfo->MessageLength.b[0] << 16) +
	       (msgInfo->MessageLength.b[1] << 8) + msgInfo->MessageLength.b[2];
}

static struct TfaVolumeStepMessageInfo *
tfaContGetNextmsgInfo(struct TfaVolumeStepMessageInfo *msgInfo)
{
	char *p = (char *)msgInfo;
	int msgLen = tfaContGetmsgLen(msgInfo);
	int type = msgInfo->MessageType;

	p += sizeof(msgInfo->MessageType) + sizeof(msgInfo->MessageLength);
	if (type == 3)
		p += msgLen;
	else
		p += msgLen * 3;

	return (struct TfaVolumeStepMessageInfo *)p;
}

static struct TfaVolumeStepRegisterInfo *
tfaContGetNextRegFromEndInfo(struct TfaVolumeStepMessageInfo *msgInfo)
{
	char *p = (char *)msgInfo;

	p += sizeof(msgInfo->NrOfMessages);
	return (struct TfaVolumeStepRegisterInfo *)p;
}

static struct TfaVolumeStepRegisterInfo *
tfaContGetRegForVstep(struct TfaVolumeStepMax2File *vp, int idx)
{
	int i, j, nrMessage;

	struct TfaVolumeStepRegisterInfo *regInfo =
		(struct TfaVolumeStepRegisterInfo *)vp->vstepsBin;
	struct TfaVolumeStepMessageInfo *msgInfo = NULL;

	for (i = 0; i < idx; i++) {
		msgInfo = tfaContGetmsgInfoFromReg(regInfo);
		nrMessage = msgInfo->NrOfMessages;

		for (j = 0; j < nrMessage; j++) {
			msgInfo = tfaContGetNextmsgInfo(msgInfo);
		}
		regInfo = tfaContGetNextRegFromEndInfo(msgInfo);
	}

	return regInfo;
}

#pragma pack(push, 1)
struct tfa_partial_msg_block {
	uint8_t offset;
	uint16_t change;
	uint8_t update[16][3];
};
#pragma pack(pop)

static enum tfa_error tfaContWriteVstepMax2_One(
	struct tfa_device *tfa, struct TfaVolumeStepMessageInfo *new_msg,
	struct TfaVolumeStepMessageInfo *old_msg, int enable_partial_update)
{
	enum tfa_error err = tfa_error_ok;
	int len = (tfaContGetmsgLen(new_msg) - 1) * 3;
	char *buf = (char *)new_msg->ParameterData;
	uint8_t *partial = NULL;
	uint8_t cmdid[3];
	int use_partial_coeff = 0;

	if (enable_partial_update) {
		if (new_msg->MessageType != old_msg->MessageType) {
			pr_debug(
				"Message type differ - Disable Partial Update\n");
			enable_partial_update = 0;
		} else if (tfaContGetmsgLen(new_msg) !=
			   tfaContGetmsgLen(old_msg)) {
			pr_debug(
				"Message Length differ - Disable Partial Update\n");
			enable_partial_update = 0;
		}
	}

	if ((enable_partial_update) && (new_msg->MessageType == 1)) {
		/* No patial updates for message type 1 (Coefficients) */
		enable_partial_update = 0;
		if ((tfa->rev & 0xff) == 0x88) {
			use_partial_coeff = 1;
		} else if ((tfa->rev & 0xff) == 0x13) {
			use_partial_coeff = 1;
		}
	}

	/* Change Message Len to the actual buffer len */
	memcpy(cmdid, new_msg->CmdId, sizeof(cmdid));

	/* The algoparams and mbdrc msg id will be changed to the reset type when SBSL=0
	 * if SBSL=1 the msg will remain unchanged. It's up to the tuning engineer to choose the 'without_reset'
	 * types inside the vstep. In other words: the reset msg is applied during SBSL==0 else it remains unchanged.
	 */
	if (tfa_needs_reset(tfa) == 1) {
		if (new_msg->MessageType == 0) {
			cmdid[2] = SB_PARAM_SET_ALGO_PARAMS;
			if (tfa->verbose)
				pr_debug("P-ID for SetAlgoParams modified!\n");
		} else if (new_msg->MessageType == 2) {
			cmdid[2] = SB_PARAM_SET_MBDRC;
			if (tfa->verbose)
				pr_debug("P-ID for SetMBDrc modified!\n");
		}
	}

	/*
	 * +sizeof(struct tfa_partial_msg_block) will allow to fit one
	 * additonnal partial block If the partial update goes over the len of
	 * a regular message , we can safely write our block and check afterward
	 * that we are over the size of a usual update
	 */
	if (enable_partial_update) {
		partial = kmem_cache_alloc(tfa->cachep, GFP_KERNEL);
		if (!partial)
			pr_debug("Partial update memory error - Disabling\n");
	}

	if (partial) {
		uint8_t offset = 0, i = 0;
		uint16_t *change;
		uint8_t *n = new_msg->ParameterData;
		uint8_t *o = old_msg->ParameterData;
		uint8_t *p = partial;
		uint8_t *trim = partial;

		/* set dspFiltersReset */
		*p++ = 0x02;
		*p++ = 0x00;
		*p++ = 0x00;

		while ((o < (old_msg->ParameterData + len)) &&
		       (p < (partial + len - 3))) {
			if ((offset == 0xff) ||
			    (memcmp(n, o, 3 * sizeof(uint8_t)))) {
				*p++ = offset;
				change = (uint16_t *)p;
				*change = 0;
				p += 2;

				for (i = 0;
				     (i < 16) &&
				     (o < (old_msg->ParameterData + len));
				     i++, n += 3, o += 3) {
					if (memcmp(n, o, 3 * sizeof(uint8_t))) {
						*change |= BIT(i);
						memcpy(p, n, 3);
						p += 3;
						trim = p;
					}
				}

				offset = 0;
				*change = cpu_to_be16(*change);
			} else {
				n += 3;
				o += 3;
				offset++;
			}
		}

		if (trim == partial) {
			pr_debug("No Change in message - discarding %d bytes\n",
				 len);
			len = 0;

		} else if (trim < (partial + len - 3)) {
			pr_debug("Using partial update: %d -> %d bytes\n", len,
				 (int)(trim - partial + 3));

			/* Add the termination marker */
			memset(trim, 0x00, 3);
			trim += 3;

			/* Signal This will be a partial update */
			cmdid[2] |= BIT(6);
			buf = (char *)partial;
			len = (int)(trim - partial);
		} else {
			pr_debug("Partial too big - use regular update\n");
		}
	}

	if (use_partial_coeff) {
		err = tfa_dsp_partial_coefficients(tfa, old_msg->ParameterData,
						   new_msg->ParameterData);
	} else if (len) {
		uint8_t *buffer;

		if (tfa->verbose)
			pr_debug("Command-ID used: 0x%02x%02x%02x\n", cmdid[0],
				 cmdid[1], cmdid[2]);

		buffer = kmem_cache_alloc(tfa->cachep, GFP_KERNEL);
		if (buffer == NULL) {
			err = tfa_error_fail;
		} else {
			memcpy(&buffer[0], cmdid, 3);
			memcpy(&buffer[3], buf, len);
			err = tfa_dsp_msg(tfa, 3 + len, (char *)buffer);
			kmem_cache_free(tfa->cachep, buffer);
		}
	}

	if (partial)
		kmem_cache_free(tfa->cachep, partial);

	return err;
}

static enum tfa_error tfaContWriteVstepMax2(struct tfa_device *tfa,
						struct TfaVolumeStepMax2File *vp,
						int vstep_idx,
						int vstep_msg_idx)
{
	enum tfa_error err = tfa_error_ok;
	struct TfaVolumeStepRegisterInfo *regInfo = NULL;
	struct TfaVolumeStepMessageInfo *msgInfo = NULL, *p_msgInfo = NULL;
	struct TfaBitfield bitF;
	int i, nrMessages, enp = tfa->partial_enable;

	if (vstep_idx >= vp->NrOfVsteps) {
		pr_debug("Volumestep %d is not available\n", vstep_idx);
		return tfa_error_bad_param;
	}

	if (tfa->p_regInfo == NULL) {
		if (tfa->verbose)
			pr_debug("Initial vstep write\n");
		enp = 0;
	}

	regInfo = tfaContGetRegForVstep(vp, vstep_idx);

	msgInfo = tfaContGetmsgInfoFromReg(regInfo);
	nrMessages = msgInfo->NrOfMessages;

	if (enp) {
		p_msgInfo = tfaContGetmsgInfoFromReg(tfa->p_regInfo);
		if (nrMessages != p_msgInfo->NrOfMessages) {
			pr_debug(
				"Message different - Disable partial update\n");
			enp = 0;
		}
	}

	for (i = 0; i < nrMessages; i++) {
		/* Messagetype(3) is Smartstudio Info! Dont send this! */
		if (msgInfo->MessageType == 3) {
			/* MessageLength is in bytes */
			msgInfo = tfaContGetNextmsgInfo(msgInfo);
			if (enp)
				p_msgInfo = tfaContGetNextmsgInfo(p_msgInfo);
			continue;
		}

		/* If no vstepMsgIndex is passed on, all message needs to be send */
		if ((vstep_msg_idx >= TFA_MAX_VSTEP_MSG_MARKER) ||
		    (vstep_msg_idx == i)) {
			err = tfaContWriteVstepMax2_One(tfa, msgInfo, p_msgInfo,
							enp);
			if (err != tfa_error_ok) {
				/*
				 * Force a full update for the next write
				 * As the current status of the DSP is unknown
				 */
				tfa->p_regInfo = NULL;
				return err;
			}
		}

		msgInfo = tfaContGetNextmsgInfo(msgInfo);
		if (enp)
			p_msgInfo = tfaContGetNextmsgInfo(p_msgInfo);
	}

	tfa->p_regInfo = regInfo;

	for (i = 0; i < regInfo->NrOfRegisters * 2; i++) {
		/* Byte swap the datasheetname */
		bitF.field = (uint16_t)(regInfo->registerInfo[i] >> 8) |
			     (regInfo->registerInfo[i] << 8);
		i++;
		bitF.value = (uint16_t)regInfo->registerInfo[i] >> 8;
		err = tfaRunWriteBitfield(tfa, bitF);
		if (err != tfa_error_ok)
			return err;
	}

	/* Save the current vstep */
	tfa_dev_set_swvstep(tfa, (unsigned short)vstep_idx);

	return err;
}

/*
 * Write DRC message to the dsp
 * If needed modify the cmd-id
 */

static enum tfa_error tfaContWriteDrcFile(struct tfa_device *tfa, int size,
				       uint8_t data[])
{
	enum tfa_error err = tfa_error_ok;
	uint8_t *msg = NULL;

	msg = kmem_cache_alloc(tfa->cachep, GFP_KERNEL);
	if (msg == NULL)
		return tfa_error_fail;
	memcpy(msg, data, size);

	if (TFA_GET_BF(tfa, SBSL) == 0) {
		/* Only do this when not set already */
		if (msg[2] != SB_PARAM_SET_MBDRC) {
			msg[2] = SB_PARAM_SET_MBDRC;

			if (tfa->verbose) {
				pr_debug("P-ID for SetMBDrc modified!: ");
				pr_debug("Command-ID used: 0x%02x%02x%02x\n",
					 msg[0], msg[1], msg[2]);
			}
		}
	}

	/* Send cmdId + payload to dsp */
	err = tfa_dsp_msg(tfa, size, (const char *)msg);

	kmem_cache_free(tfa->cachep, msg);

	return err;
}

/*
 * write a parameter file to the device
 * The VstepIndex and VstepMsgIndex are only used to write a specific msg from the vstep file.
 */
enum tfa_error tfaContWriteFile(struct tfa_device *tfa, struct TfaFileDsc *file,
				    int vstep_idx, int vstep_msg_idx)
{
	enum tfa_error err = tfa_error_ok;
	struct TfaHeader *hdr = (struct TfaHeader *)file->data;
	enum TfaHeaderType type;
	int size, i;
	char subVerString[8] = { 0 };
	int subversion = 0;

	if (tfa->verbose) {
		tfaContShowHeader(hdr);
	}

	type = (enum TfaHeaderType)hdr->id;
	if (type == msgHdr || type == volstepHdr) {
		subVerString[0] = hdr->subversion[0];
		subVerString[1] = hdr->subversion[1];
		subVerString[2] = '\0';

		sscanf(subVerString, "%d", &subversion);

		if ((subversion > 0) && (((hdr->customer[0]) == 'A') &&
					 ((hdr->customer[1]) == 'P') &&
					 ((hdr->customer[2]) == 'I') &&
					 ((hdr->customer[3]) == 'V'))) {
			/* Temporary workaround (example: For climax --calibrate scenario for probus devices) */
			err = tfaGetFwApiVersion(
				tfa, (unsigned char *)&tfa->fw_itf_ver[0]);
			if (err) {
				pr_debug("[%s] cannot get FWAPI error = %d\n",
					 __func__, err);
				return err;
			}
			for (i = 0; i < 4; i++) {
				if (tfa->fw_itf_ver[i] !=
				    hdr->customer[i + 4]) {
					/* +4 to skip "?PIV" string part */
					pr_err(
						"Error: tfaContWriteFile: Expected FW API version = %d.%d.%d.%d, Msg File version: %d.%d.%d.%d\n",
						tfa->fw_itf_ver[0],
						tfa->fw_itf_ver[1],
						tfa->fw_itf_ver[2],
						tfa->fw_itf_ver[3],
						hdr->customer[4],
						hdr->customer[5],
						hdr->customer[6],
						hdr->customer[7]);
					return tfa_error_bad_param;
				}
			}
		}
	}

	switch (type) {
	case msgHdr: /* generic DSP message */
		size = hdr->size - sizeof(struct TfaMsgFile);
		err = tfa_dsp_msg(tfa, size,
				  (const char *)((struct TfaMsgFile *)hdr)->data);
		break;
	case volstepHdr:
		err = tfaContWriteVstepMax2(tfa, (struct TfaVolumeStepMax2File *)hdr,
					    vstep_idx, vstep_msg_idx);
		break;
	case speakerHdr:
		/* Remove header and xml_id */
		size = hdr->size - sizeof(struct TfaSpkHeader) -
		       sizeof(struct TfaFWVer);

		err = tfa_dsp_msg(
			tfa, size,
			(const char *)(((struct TfaSpeakerFile *)hdr)->data +
				       (sizeof(struct TfaFWVer))));
		break;
	case presetHdr:
		size = hdr->size - sizeof(struct TfaPresetFile);
		err = tfa98xx_dsp_write_preset(
			tfa, size,
			(const unsigned char *)((struct TfaPresetFile *)hdr)->data);
		break;
	case equalizerHdr:
		err = tfa_cont_write_filterbank(
			tfa, ((struct TfaEqualizerFile *)hdr)->filter);
		break;
	case patchHdr:
		size = hdr->size - sizeof(struct TfaPatchFile); /* size is total length */
		err = tfa_dsp_patch(
			tfa, size,
			(const unsigned char *)((struct TfaPatchFile *)hdr)->data);
		break;
	case configHdr:
		size = hdr->size - sizeof(struct TfaConfigFile);
		err = tfa98xx_dsp_write_config(
			tfa, size,
			(const unsigned char *)((struct TfaConfigFile *)hdr)->data);
		break;
	case drcHdr:
		if (hdr->version[0] == TFA_DR3_VERSION) {
			/* Size is total size - hdrsize(36) - xmlversion(3) */
			size = hdr->size - sizeof(struct TfaDrcFile2);
			err = tfaContWriteDrcFile(tfa, size,
						  ((struct TfaDrcFile2 *)hdr)->data);
		} else {
			/*
			 * The DRC file is split as:
			 * 36 bytes for generic header (customer, application, and type)
			 * 127x3 (381) bytes first block contains the device and sample rate
			 *				independent settings
			 * 127x3 (381) bytes block the device and sample rate specific values.
			 * The second block can always be recalculated from the first block,
			 * if vlsCal and the sample rate are known.
			 */
/* size = hdr->size - sizeof(struct TfaDrcFile); */
			size = 381; /* fixed size for first block */

/* +381 is done to only send the second part of the drc block */
			err = tfa98xx_dsp_write_drc(
				tfa, size,
				((const unsigned char *)((struct TfaDrcFile *)hdr)->data +
				 381));
		}
		break;
	case infoHdr:
		/* Ignore */
		break;
	default:
		pr_err("Header is of unknown type: 0x%x\n", type);
		return tfa_error_bad_param;
	}

	return err;
}

/**
 * get the 1st of this dsc type this devicelist
 */
static struct TfaDescPtr *tfa_cnt_get_dsc(struct TfaContainer *cnt,
				     enum TfaDescriptorType type, int dev_idx)
{
	struct TfaDeviceList *dev = tfaContDevice(cnt, dev_idx);
	struct TfaDescPtr *_this;
	int i;

	if (!dev) {
		return NULL;
	}
	/* process the list until a the type is encountered */
	for (i = 0; i < dev->length; i++) {
		if (dev->list[i].type == (uint32_t)type) {
			_this = (struct TfaDescPtr *)(dev->list[i].offset +
						 (uint8_t *)cnt);
			return _this;
		}
	}

	return NULL;
}

/**
 * get the firmware version from the patch in this devicelist
 */
int tfa_cnt_get_patch_version(struct tfa_device *tfa)
{
	struct TfaPatchFile *patchfile;
	struct TfaDescPtr *patchdsc;
	uint8_t *data;
	int size, version;

	if (tfa->cnt == NULL)
		return -1;

	patchdsc = tfa_cnt_get_dsc(tfa->cnt, dscPatch, tfa->dev_idx);
	if (patchdsc == NULL)
		return -1;
	patchdsc += 2; /* first the filename dsc and filesize, so skip them */
	patchfile = (struct TfaPatchFile *)patchdsc;

	size = patchfile->hdr.size - sizeof(struct TfaPatchFile);
	data = patchfile->data;

	version =
		(data[size - 3] << 16) + (data[size - 2] << 8) + data[size - 1];

	return version;
}

/*
 * lookup slave and return device index
 */
int tfa_cont_get_idx(struct tfa_device *tfa)
{
	struct TfaDeviceList *dev = NULL;
	int i;

	for (i = 0; i < tfa->cnt->ndev; i++) {
		dev = tfaContDevice(tfa->cnt, i);
		if (dev->dev == tfa->slave_address)
			break;
	}
	if (i == tfa->cnt->ndev)
		return -1;

	return i;
}

/*
 * write a bit field
 */
enum tfa_error tfaRunWriteBitfield(struct tfa_device *tfa, struct TfaBitfield bf)
{
	enum tfa_error error;
	uint16_t value;
	union {
		uint16_t field;
		struct TfaBfEnum Enum;
	} bfUni;

	value = bf.value;
	bfUni.field = bf.field;
	error = tfa->dev_ops.tfa_set_bitfield(tfa, bfUni.field, value);

	return error;
}

/*
 dsp mem direct write
 */
static enum tfa_error tfaRunWriteDspMem(struct tfa_device *tfa,
					    struct TfaDspMem *cfmem)
{
	enum tfa_error error = tfa_error_ok;
	int i;

	for (i = 0; i < cfmem->size; i++) {
		if (tfa->verbose)
			pr_debug("dsp mem (%d): 0x%02x=0x%04x\n", cfmem->type,
				 cfmem->address, cfmem->words[i]);

		error = tfa_mem_write(tfa, cfmem->address++, cfmem->words[i],
				      cfmem->type);
		if (error)
			return error;
	}

	return error;
}

/*
 * write filter payload to DSP
 *	note that the data is in an aligned union for all filter variants
 *	the aa data is used but it's the same for all of them
 */
static enum tfa_error tfaRunWriteFilter(struct tfa_device *tfa,
					    union TfaContBiquad *bq)
{
	enum tfa_error error = tfa_error_ok;
	enum Tfa98xx_DMEM dmem;
	uint16_t address;
	uint8_t data[3 * 3 + sizeof(bq->aa.bytes)];
	int i, channel = 0, runs = 1;
	int8_t saved_index =
		bq->aa.index; /* This is used to set back the index */

	/* Channel=1 is primary, Channel=2 is secondary*/
	if (bq->aa.index > 100) {
		bq->aa.index -= 100;
		channel = 2;
	} else if (bq->aa.index > 50) {
		bq->aa.index -= 50;
		channel = 1;
	} else if ((tfa->rev & 0xff) == 0x88) {
		runs = 2;
	}

	if (tfa->verbose) {
		if (channel == 2)
			pr_debug("filter[%d, S]", bq->aa.index);
		else if (channel == 1)
			pr_debug("filter[%d, P]", bq->aa.index);
		else
			pr_debug("filter[%d]", bq->aa.index);
	}

	for (i = 0; i < runs; i++) {
		if (runs == 2)
			channel++;

		/* get the target address for the filter on this device */
		dmem = tfa98xx_filter_mem(tfa, bq->aa.index, &address, channel);
		if (dmem == Tfa98xx_DMEM_ERR) {
			if (tfa->verbose) {
				pr_debug(
					"Warning: XFilter settings are applied via msg file (ini filter[x] format is skipped).\n");
			}
			/* Dont exit with an error here, We could continue without problems */
			return tfa_error_ok;
		}

		/* send a DSP memory message that targets the devices specific memory for the filter
		 * msg params: which_mem, start_offset, num_words
		 */
		memset(data, 0, 3 * 3);
		data[2] = dmem; /* output[0] = which_mem */
		data[4] = address >> 8; /* output[1] = start_offset */
		data[5] = address & 0xff;
		data[8] = sizeof(bq->aa.bytes) / 3; /*output[2] = num_words */
		memcpy(&data[9], bq->aa.bytes,
		       sizeof(bq->aa.bytes)); /* payload */

		error = tfa_dsp_cmd_id_write(tfa, MODULE_FRAMEWORK,
					     FW_PAR_ID_SET_MEMORY, sizeof(data),
					     data);
	}

	/* Because we can load the same filters multiple times
	 * For example: When we switch profile we re-write in operating mode.
	 * We then need to remember the index (primary, secondary or both)
	 */
	bq->aa.index = saved_index;

	return error;
}

/*
 * write the register based on the input address, value and mask
 *	only the part that is masked will be updated
 */
static enum tfa_error tfaRunWriteRegister(struct tfa_device *tfa,
					      struct TfaRegpatch *reg)
{
	enum tfa_error error;
	uint16_t value, newvalue;

	if (tfa->verbose)
		pr_debug("register: 0x%02x=0x%04x (msk=0x%04x)\n", reg->address,
			 reg->value, reg->mask);

	error = tfa_reg_read(tfa, reg->address, &value);
	if (error)
		return error;

	value &= ~reg->mask;
	newvalue = reg->value & reg->mask;

	value |= newvalue;
	error = tfa_reg_write(tfa, reg->address, value);

	return error;
}

/* write reg and bitfield items in the devicelist to the target */
enum tfa_error tfaContWriteRegsDev(struct tfa_device *tfa)
{
	struct TfaDeviceList *dev = tfaContDevice(tfa->cnt, tfa->dev_idx);
	struct TfaBitfield *bitF;
	int i;
	enum tfa_error err = tfa_error_ok;

	if (!dev) {
		return tfa_error_bad_param;
	}

	/* process the list until a patch, file of profile is encountered */
	for (i = 0; i < dev->length; i++) {
		if (dev->list[i].type == dscPatch ||
		    dev->list[i].type == dscFile ||
		    dev->list[i].type == dscProfile)
			break;

		if (dev->list[i].type == dscBitfield) {
			bitF = (struct TfaBitfield *)(dev->list[i].offset +
						 (uint8_t *)tfa->cnt);
			err = tfaRunWriteBitfield(tfa, *bitF);
		}
		if (dev->list[i].type == dscRegister) {
			err = tfaRunWriteRegister(
				tfa, (struct TfaRegpatch *)(dev->list[i].offset +
						       (char *)tfa->cnt));
		}

		if (err)
			break;
	}

	return err;
}

/* write reg and bitfield items in the profilelist the target */
enum tfa_error tfaContWriteRegsProf(struct tfa_device *tfa, int prof_idx)
{
	struct TfaProfileList *prof =
		tfaContGetDevProfList(tfa->cnt, tfa->dev_idx, prof_idx);
	struct TfaBitfield *bitf;
	unsigned int i;
	enum tfa_error err = tfa_error_ok;

	if (!prof) {
		return tfa_error_bad_param;
	}

	if (tfa->verbose)
		pr_debug("----- profile: %s (%d) -----\n",
			 tfaContGetString(tfa->cnt, &prof->name), prof_idx);

	/* process the list until the end of the profile or the default section */
	for (i = 0; i < tfa_cnt_prof_nitems(prof); i++) {
		/* We only want to write the values before the default section when we switch profile */
		if (prof->list[i].type == dscDefault)
			break;

		if (prof->list[i].type == dscBitfield) {
			bitf = (struct TfaBitfield *)(prof->list[i].offset +
						 (uint8_t *)tfa->cnt);
			err = tfaRunWriteBitfield(tfa, *bitf);
		}
		if (prof->list[i].type == dscRegister) {
			err = tfaRunWriteRegister(
				tfa, (struct TfaRegpatch *)(prof->list[i].offset +
						       (char *)tfa->cnt));
		}
		if (err)
			break;
	}
	return err;
}

/* write	patchfile in the devicelist to the target */
enum tfa_error tfaContWritePatch(struct tfa_device *tfa)
{
	enum tfa_error err = tfa_error_ok;
	struct TfaDeviceList *dev = tfaContDevice(tfa->cnt, tfa->dev_idx);
	struct TfaFileDsc *file;
	struct TfaPatchFile *patchfile;
	int size, i;

	if (!dev) {
		return tfa_error_bad_param;
	}
	/* process the list until a patch	is encountered */
	for (i = 0; i < dev->length; i++) {
		if (dev->list[i].type == dscPatch) {
			file = (struct TfaFileDsc *)(dev->list[i].offset +
						(uint8_t *)tfa->cnt);
			patchfile = (struct TfaPatchFile *)&file->data;
			if (tfa->verbose)
				tfaContShowHeader(&patchfile->hdr);
			size = patchfile->hdr.size -
			       sizeof(struct TfaPatchFile); /* size is total length */
			err = tfa_dsp_patch(
				tfa, size,
				(const unsigned char *)patchfile->data);
			if (err)
				return err;
		}
	}

	return tfa_error_ok;
}

/**
 * Create a buffer which can be used to send to the dsp.
 */
static void create_dsp_buffer_msg(struct tfa_device *tfa, struct TfaMsg *msg,
				  char *buffer, int *size)
{
	int i, nr = 0;

	(void)tfa;

	/* Copy cmdId. Remember that the cmdId is reversed */
	buffer[nr++] = msg->cmdId[2];
	buffer[nr++] = msg->cmdId[1];
	buffer[nr++] = msg->cmdId[0];

	/* Copy the data to the buffer */
	for (i = 0; i < msg->msg_size; i++) {
		buffer[nr++] = (uint8_t)((msg->data[i] >> 16) & 0xffff);
		buffer[nr++] = (uint8_t)((msg->data[i] >> 8) & 0xff);
		buffer[nr++] = (uint8_t)(msg->data[i] & 0xff);
	}

	*size = nr;
}

/* write all	param files in the devicelist to the target */
enum tfa_error tfaContWriteFiles(struct tfa_device *tfa)
{
	struct TfaDeviceList *dev = tfaContDevice(tfa->cnt, tfa->dev_idx);
	struct TfaFileDsc *file;
	enum tfa_error err = tfa_error_ok;
	char buffer[(MEMTRACK_MAX_WORDS * 3) + 3] = {
		0
	}; /* every word requires 3 and 3 is the msg */
	int i, size = 0;

	if (!dev) {
		return tfa_error_bad_param;
	}
	/* process the list and write all files	*/
	for (i = 0; i < dev->length; i++) {
		if (dev->list[i].type == dscFile) {
			file = (struct TfaFileDsc *)(dev->list[i].offset +
						(uint8_t *)tfa->cnt);
			if (tfaContWriteFile(tfa, file, 0,
					     TFA_MAX_VSTEP_MSG_MARKER)) {
				return tfa_error_bad_param;
			}
		}

		if (dev->list[i].type == dscSetInputSelect ||
		    dev->list[i].type == dscSetOutputSelect ||
		    dev->list[i].type == dscSetProgramConfig ||
		    dev->list[i].type == dscSetLagW ||
		    dev->list[i].type == dscSetGains ||
		    dev->list[i].type == dscSetvBatFactors ||
		    dev->list[i].type == dscSetSensesCal ||
		    dev->list[i].type == dscSetSensesDelay ||
		    dev->list[i].type == dscSetMBDrc ||
		    dev->list[i].type == dscSetFwkUseCase ||
		    dev->list[i].type == dscSetVddpConfig) {
			create_dsp_buffer_msg(tfa,
					      (struct TfaMsg *)(dev->list[i].offset +
							   (char *)tfa->cnt),
					      buffer, &size);
			if (tfa->verbose) {
				pr_debug("command: %s=0x%02x%02x%02x\n",
					 tfaContGetCommandString(
						 dev->list[i].type),
					 (unsigned char)buffer[0],
					 (unsigned char)buffer[1],
					 (unsigned char)buffer[2]);
			}

			err = tfa_dsp_msg(tfa, size, buffer);
		}

		if (dev->list[i].type == dscCmd) {
			size = *(uint16_t *)(dev->list[i].offset +
					     (char *)tfa->cnt);

			err = tfa_dsp_msg(tfa, size,
					  dev->list[i].offset + 2 +
						  (char *)tfa->cnt);
			if (tfa->verbose) {
				const char *cmd_id = dev->list[i].offset + 2 +
						     (char *)tfa->cnt;
				pr_debug("Writing cmd=0x%02x%02x%02x\n",
					 (uint8_t)cmd_id[0], (uint8_t)cmd_id[1],
					 (uint8_t)cmd_id[2]);
			}
		}
		if (err != tfa_error_ok)
			break;

		if (dev->list[i].type == dscCfMem) {
			err = tfaRunWriteDspMem(
				tfa, (struct TfaDspMem *)(dev->list[i].offset +
						     (uint8_t *)tfa->cnt));
		}

		if (err != tfa_error_ok)
			break;
	}

	return err;
}

/*
 *	write all  param files in the profilelist to the target
 *	this is used during startup when maybe ACS is set
 */
enum tfa_error tfaContWriteFilesProf(struct tfa_device *tfa, int prof_idx,
					 int vstep_idx)
{
	enum tfa_error err = tfa_error_ok;
	struct TfaProfileList *prof =
		tfaContGetDevProfList(tfa->cnt, tfa->dev_idx, prof_idx);
	char buffer[(MEMTRACK_MAX_WORDS * 3) + 3] = {
		0
	}; /* every word requires 3 and 3 is the msg */
	unsigned int i;
	struct TfaFileDsc *file;
	struct TfaPatchFile *patchfile;
	int size;

	if (!prof) {
		return tfa_error_bad_param;
	}

	/* process the list and write all files	*/
	for (i = 0; i < tfa_cnt_prof_nitems(prof); i++) {
		switch (prof->list[i].type) {
		case dscFile:
			file = (struct TfaFileDsc *)(prof->list[i].offset +
						(uint8_t *)tfa->cnt);
			err = tfaContWriteFile(tfa, file, vstep_idx,
					       TFA_MAX_VSTEP_MSG_MARKER);
			break;
		case dscPatch:
			file = (struct TfaFileDsc *)(prof->list[i].offset +
						(uint8_t *)tfa->cnt);
			patchfile = (struct TfaPatchFile *)&file->data;
			if (tfa->verbose)
				tfaContShowHeader(&patchfile->hdr);
			size = patchfile->hdr.size -
			       sizeof(struct TfaPatchFile); /* size is total length */
			err = tfa_dsp_patch(
				tfa, size,
				(const unsigned char *)patchfile->data);
			break;
		case dscCfMem:
			err = tfaRunWriteDspMem(
				tfa, (struct TfaDspMem *)(prof->list[i].offset +
						     (uint8_t *)tfa->cnt));
			break;
		case dscSetInputSelect:
		case dscSetOutputSelect:
		case dscSetProgramConfig:
		case dscSetLagW:
		case dscSetGains:
		case dscSetvBatFactors:
		case dscSetSensesCal:
		case dscSetSensesDelay:
		case dscSetMBDrc:
		case dscSetFwkUseCase:
		case dscSetVddpConfig:
			create_dsp_buffer_msg(
				tfa,
				(struct TfaMsg *)(prof->list[i].offset +
					     (uint8_t *)tfa->cnt),
				buffer, &size);
			if (tfa->verbose) {
				pr_debug("command: %s=0x%02x%02x%02x\n",
					 tfaContGetCommandString(
						 prof->list[i].type),
					 (unsigned char)buffer[0],
					 (unsigned char)buffer[1],
					 (unsigned char)buffer[2]);
			}

			err = tfa_dsp_msg(tfa, size, buffer);
			break;
		case dscCmd:
			size = *(uint16_t *)(prof->list[i].offset +
					     (char *)tfa->cnt);

			err = tfa_dsp_msg(tfa, size,
					  prof->list[i].offset + 2 +
						  (char *)tfa->cnt);
			if (tfa->verbose) {
				const char *cmd_id = prof->list[i].offset + 2 +
						     (char *)tfa->cnt;
				pr_debug("Writing cmd=0x%02x%02x%02x\n",
					 (uint8_t)cmd_id[0], (uint8_t)cmd_id[1],
					 (uint8_t)cmd_id[2]);
			}
			break;
		default:
			/* ignore any other type */
			break;
		}
	}

	return err;
}

static enum tfa_error tfaContWriteItem(struct tfa_device *tfa,
					   struct TfaDescPtr *dsc)
{
	enum tfa_error err = tfa_error_ok;
	struct TfaRegpatch *reg;
	struct TfaUseCase *cas;
	struct TfaBitfield *bitf;

/* When no DSP should only write to HW registers. */
	if (tfa->ext_dsp == 0 &&
	    !(dsc->type == dscBitfield || dsc->type == dscRegister)) {
		return tfa_error_ok;
	}

	switch (dsc->type) {
	case dscDefault:
	case dscDevice: /* ignore */
	case dscProfile: /* profile list */
		break;
	case dscRegister: /* register patch */
		reg = (struct TfaRegpatch *)(dsc->offset + (uint8_t *)tfa->cnt);
		return tfaRunWriteRegister(tfa, reg);
/* pr_debug("$0x%2x=0x%02x, 0x%02x\n", reg->address, reg->mask, reg->value); */
		break;
	case dscString: /* ascii: zero terminated string */
		pr_debug(";string: %s\n", tfaContGetString(tfa->cnt, dsc));
		break;
	case dscFile: /* filename + file contents */
	case dscPatch:
		break;
	case dscMode:
		cas = (struct TfaUseCase *)(dsc->offset + (uint8_t *)tfa->cnt);
		if (cas->value == Tfa98xx_Mode_RCV)
			tfa98xx_select_mode(tfa, Tfa98xx_Mode_RCV);
		else
			tfa98xx_select_mode(tfa, Tfa98xx_Mode_Normal);
		break;
	case dscCfMem:
		err = tfaRunWriteDspMem(
			tfa,
			(struct TfaDspMem *)(dsc->offset + (uint8_t *)tfa->cnt));
		break;
	case dscBitfield:
		bitf = (struct TfaBitfield *)(dsc->offset + (uint8_t *)tfa->cnt);
		return tfaRunWriteBitfield(tfa, *bitf);
		break;
	case dscFilter:
		return tfaRunWriteFilter(
			tfa,
			(union TfaContBiquad *)(dsc->offset + (uint8_t *)tfa->cnt));
		break;
	}

	return err;
}

static unsigned int tfa98xx_sr_from_field(unsigned int field)
{
	switch (field) {
	case 0:
		return 8000;
	case 1:
		return 11025;
	case 2:
		return 12000;
	case 3:
		return 16000;
	case 4:
		return 22050;
	case 5:
		return 24000;
	case 6:
		return 32000;
	case 7:
		return 44100;
	case 8:
		return 48000;
	default:
		return 0;
	}
}

unsigned int tfa98xx_get_profile_sr(struct tfa_device *tfa,
				    unsigned int prof_idx)
{
	struct TfaBitfield *bitf;
	unsigned int i;
	struct TfaDeviceList *dev;
	struct TfaProfileList *prof;
	int fs_profile = -1;

	dev = tfaContDevice(tfa->cnt, tfa->dev_idx);
	if (!dev)
		return 0;

	prof = tfaContGetDevProfList(tfa->cnt, tfa->dev_idx, prof_idx);
	if (!prof)
		return 0;

	/* Check profile fields first */
	for (i = 0; i < tfa_cnt_prof_nitems(prof); i++) {
		if (prof->list[i].type == dscDefault)
			break;

		/* check for profile settingd (AUDFS) */
		if (prof->list[i].type == dscBitfield) {
			bitf = (struct TfaBitfield *)(prof->list[i].offset +
						 (uint8_t *)tfa->cnt);
			if (bitf->field == TFA_FAM(tfa, AUDFS)) {
				fs_profile = bitf->value;
				break;
			}
		}
	}

	if (tfa->verbose)
		pr_debug("%s - profile fs: 0x%x = %dHz (%d - %d)\n", __func__,
			 fs_profile, tfa98xx_sr_from_field(fs_profile),
			 tfa->dev_idx, prof_idx);

	if (fs_profile != -1)
		return tfa98xx_sr_from_field(fs_profile);

	/* Check for container default setting */
	/* process the list until a patch, file of profile is encountered */
	for (i = 0; i < dev->length; i++) {
		if (dev->list[i].type == dscPatch ||
		    dev->list[i].type == dscFile ||
		    dev->list[i].type == dscProfile)
			break;

		if (dev->list[i].type == dscBitfield) {
			bitf = (struct TfaBitfield *)(dev->list[i].offset +
						 (uint8_t *)tfa->cnt);
			if (bitf->field == TFA_FAM(tfa, AUDFS)) {
				fs_profile = bitf->value;
				break;
			}
		}
		/* Ignore register case */
	}

	if (tfa->verbose)
		pr_debug("%s - default fs: 0x%x = %dHz (%d - %d)\n", __func__,
			 fs_profile, tfa98xx_sr_from_field(fs_profile),
			 tfa->dev_idx, prof_idx);

	if (fs_profile != -1)
		return tfa98xx_sr_from_field(fs_profile);

	return 48000; /* default of HW */
}

static enum tfa_error get_sample_rate_info(struct tfa_device *tfa,
					       struct TfaProfileList *prof,
					       struct TfaProfileList *previous_prof,
					       int fs_previous_profile)
{
	enum tfa_error err = tfa_error_ok;
	struct TfaBitfield *bitf;
	unsigned int i;
	int fs_default_profile = 8; /* default is 48kHz */
	int fs_next_profile = 8; /* default is 48kHz */

	/* ---------- default settings previous profile ---------- */
	for (i = 0; i < tfa_cnt_prof_nitems(previous_prof); i++) {
		/* Search for the default section */
		if (i == 0) {
			while (i < tfa_cnt_prof_nitems(previous_prof) &&
			       previous_prof->list[i].type != dscDefault) {
				i++;
			}
			i++;
		}

		/* Only if we found the default section search for AUDFS */
		if (i < tfa_cnt_prof_nitems(previous_prof)) {
			if (previous_prof->list[i].type == dscBitfield) {
				bitf = (struct TfaBitfield *)(previous_prof->list[i]
								 .offset +
							 (uint8_t *)tfa->cnt);
				if (bitf->field == TFA_FAM(tfa, AUDFS)) {
					fs_default_profile = bitf->value;
					break;
				}
			}
		}
	}

	/* ---------- settings next profile ---------- */
	for (i = 0; i < tfa_cnt_prof_nitems(prof); i++) {
		/* We only want to write the values before the default section */
		if (prof->list[i].type == dscDefault)
			break;
		/* search for AUDFS */
		if (prof->list[i].type == dscBitfield) {
			bitf = (struct TfaBitfield *)(prof->list[i].offset +
						 (uint8_t *)tfa->cnt);
			if (bitf->field == TFA_FAM(tfa, AUDFS)) {
				fs_next_profile = bitf->value;
				break;
			}
		}
	}

	/* Enable if needed for debugging!
	if (tfa->verbose) {
		pr_debug("sample rate from the previous profile: %d\n", fs_previous_profile);
		pr_debug("sample rate in the default section: %d\n", fs_default_profile);
		pr_debug("sample rate for the next profile: %d\n", fs_next_profile);
	}
	*/

	if (fs_next_profile != fs_default_profile) {
		if (tfa->verbose)
			pr_debug("Writing delay tables for AUDFS=%d\n",
				 fs_next_profile);

		/* If the AUDFS from the next profile is not the same as
		 * the AUDFS from the default we need to write new delay tables
		 */
		err = tfa->dev_ops.dsp_write_tables(tfa, fs_next_profile);
	} else if (fs_default_profile != fs_previous_profile) {
		if (tfa->verbose)
			pr_debug("Writing delay tables for AUDFS=%d\n",
				 fs_default_profile);

		/* But if we do not have a new AUDFS in the next profile and
		 * the AUDFS from the default profile is not the same as the AUDFS
		 * from the previous profile we also need to write new delay tables
		 */
		err = tfa->dev_ops.dsp_write_tables(tfa, fs_default_profile);
	}

	return err;
}
/*
 *	process all items in the profilelist
 *	NOTE an error return during processing will leave the device muted
 *
 */
enum tfa_error tfaContWriteProfile(struct tfa_device *tfa, int prof_idx,
				       int vstep_idx)
{
	enum tfa_error err = tfa_error_ok;
	struct TfaProfileList *prof =
		tfaContGetDevProfList(tfa->cnt, tfa->dev_idx, prof_idx);
	struct TfaProfileList *previous_prof = tfaContGetDevProfList(
		tfa->cnt, tfa->dev_idx, tfa_dev_get_swprof(tfa));
	char buffer[(MEMTRACK_MAX_WORDS * 4) + 4] = {
		0
	}; /* every word requires 3 or 4 bytes, and 3 or 4 is the msg */
	unsigned int i, k = 0, j = 0, tries = 0;
	struct TfaFileDsc *file;
	int manstate, size = 0, ready,
		      fs_previous_profile = 8; /* default fs is 48kHz*/

	if (!prof || !previous_prof) {
		pr_err("Error trying to get the (previous) swprofile\n");
		return tfa_error_bad_param;
	}

	/* We only make a power cycle when the profiles are not in the same group */
	if (prof->group == previous_prof->group && prof->group != 0) {
		if (tfa->verbose) {
			pr_debug(
				"The new profile (%s) is in the same group as the current profile (%s)\n",
				tfaContGetString(tfa->cnt, &prof->name),
				tfaContGetString(tfa->cnt,
						 &previous_prof->name));
		}
	} else {
		/* Get current sample rate before we start switching */
		fs_previous_profile = TFA_GET_BF(tfa, AUDFS);

		/* clear SBSL to make sure we stay in initCF state */
		TFA_SET_BF_VOLATILE(tfa, SBSL, 0);

		/* When we switch profile we first power down the subsystem
		 * This should only be done when we are in operating mode
		 */
		if (tfa_is_94_N2_device(tfa))
			manstate = tfa_get_bf(tfa, TFA9894N2_BF_MANSTATE);
		else if ((tfa->rev & 0xff) == 0x75)
			manstate = tfa_get_bf(tfa, TFA9875_BF_MANSTATE);
		else
			manstate = TFA_GET_BF(tfa, MANSTATE);
		if (manstate >= 6) {
			err = tfa98xx_powerdown(tfa, 1);
			if (err)
				return err;

			/* Wait until we are in PLL powerdown */
			tries = 0;
			do {
				err = tfa98xx_dsp_system_stable(tfa, &ready);

				if (tfa_is_94_N2_device(tfa))
					manstate = tfa_get_bf(
						tfa, TFA9894N2_BF_MANSTATE);
				else if ((tfa->rev & 0xff) == 0x75)
					manstate = tfa_get_bf(
						tfa, TFA9875_BF_MANSTATE);
				else
					manstate = TFA_GET_BF(tfa, MANSTATE);
				if (manstate == 6) {
					TFA_SET_BF_VOLATILE(tfa, SBSL, 1);
					msleep_interruptible(
						10); /* wait 10ms to avoid busload */
					err = tfa98xx_powerdown(tfa, 1);
					if (err)
						return err;
				} else if (manstate == 0) {
					/* Reset SBSL back after powering down */
					TFA_SET_BF_VOLATILE(tfa, SBSL, 0);
				}

				if (!ready)
					break;
				else
					msleep_interruptible(
						10); /* wait 10ms to avoid busload */
				tries++;
			} while (tries <= 100);

			if (tries > 100) {
				pr_debug("Wait for PLL powerdown timed out!\n");
				return tfa_error_timeout;
			}
		} else {
			pr_debug("No need to go to powerdown now\n");
		}
	}

	/* set all bitfield settings */
	/* First set all default settings */
	if (tfa->verbose) {
		pr_debug(
			"---------- default settings profile: %s (%d) ----------\n",
			tfaContGetString(tfa->cnt, &previous_prof->name),
			tfa_dev_get_swprof(tfa));
	}

	err = tfa_show_current_state(tfa);

	/* Loop profile length */
	for (i = 0; i < tfa_cnt_prof_nitems(previous_prof); i++) {
		/* Search for the default section */
		if (i == 0) {
			while (i < tfa_cnt_prof_nitems(previous_prof) &&
			       previous_prof->list[i].type != dscDefault) {
				i++;
			}
			i++;
		}

		/* Only if we found the default section try writing the items */
		if (i < tfa_cnt_prof_nitems(previous_prof)) {
			if (tfaContWriteItem(tfa, &previous_prof->list[i]) !=
			    tfa_error_ok)
				return tfa_error_bad_param;
		}
	}

	if (tfa->verbose)
		pr_debug(
			"---------- new settings profile: %s (%d) ----------\n",
			tfaContGetString(tfa->cnt, &prof->name), prof_idx);

	/* set new settings */
	/* j: where the pass after the files resumes, the end if none stops us */
	j = tfa_cnt_prof_nitems(prof);
	for (i = 0; i < tfa_cnt_prof_nitems(prof); i++) {
		/* We only want to write the values before the default section when we switch profile */
		/* process and write all non-file items */
		switch (prof->list[i].type) {
		case dscFile:
		case dscPatch:
		case dscSetInputSelect:
		case dscSetOutputSelect:
		case dscSetProgramConfig:
		case dscSetLagW:
		case dscSetGains:
		case dscSetvBatFactors:
		case dscSetSensesCal:
		case dscSetSensesDelay:
		case dscSetMBDrc:
		case dscSetFwkUseCase:
		case dscSetVddpConfig:
		case dscCmd:
		case dscFilter:
		case dscDefault:
			/* When one of these files are found, we exit */
			j = i;
			i = tfa_cnt_prof_nitems(prof);
			break;
		default:
			err = tfaContWriteItem(tfa, &prof->list[i]);
			if (err != tfa_error_ok)
				return tfa_error_bad_param;
			break;
		}
	}

	if (strstr(tfaContGetString(tfa->cnt, &prof->name), ".standby") !=
	    NULL) {
		pr_info("Keep power down without writing files, in standby profile!\n");

		err = tfa98xx_powerdown(tfa, 1);
		if (err)
			return err;

		/* Wait until we are in PLL powerdown */
		tries = 0;
		do {
			err = tfa98xx_dsp_system_stable(tfa, &ready);
			if (!ready)
				break;
			else
				msleep_interruptible(
					10); /* wait 10ms to avoid busload */
			tries++;
		} while (tries <= 100);

		if (tries > 100) {
			pr_debug("Wait for PLL powerdown timed out!\n");
			return tfa_error_timeout;
		}

		err = tfa_show_current_state(tfa);

		return err;
	}

	if (prof->group != previous_prof->group || prof->group == 0) {
		TFA_SET_BF_VOLATILE(tfa, MANSCONF, 1);

		/* Leave powerdown state */
		err = tfa_cf_powerup(tfa);
		if (err)
			return err;

		err = tfa_show_current_state(tfa);

		/* Reset SBSL to 0 (workaround of enbl_powerswitch=0) */
		TFA_SET_BF_VOLATILE(tfa, SBSL, 0);
		/* Sending commands to DSP we need to make sure RST is 0 (otherwise we get no response)*/
		TFA_SET_BF(tfa, RST, 0);
	}

	/* Check if there are sample rate changes */
	err = get_sample_rate_info(tfa, prof, previous_prof,
				   fs_previous_profile);
	if (err)
		return err;

	/* Write files from previous profile (default section)
	 * Should only be used for the patch&trap patch (file)
	 */
	if (tfa->ext_dsp != 0) {
		for (i = 0; i < tfa_cnt_prof_nitems(previous_prof); i++) {
			/* Search for the default section */
			if (i == 0) {
				while (i < tfa_cnt_prof_nitems(previous_prof) &&
				       previous_prof->list[i].type !=
					       dscDefault) {
					i++;
				}
				i++;
			}

			/* Only if we found the default section try writing the file */
			if (i < tfa_cnt_prof_nitems(previous_prof)) {
				if (previous_prof->list[i].type == dscFile ||
				    previous_prof->list[i].type == dscPatch) {
					/* Only write this once */
					if (tfa->verbose && k == 0) {
						pr_debug(
							"---------- files default profile: %s (%d) ----------\n",
							tfaContGetString(
								tfa->cnt,
								&previous_prof
									 ->name),
							prof_idx);
						k++;
					}
					file = (struct TfaFileDsc
							*)(previous_prof
								   ->list[i]
								   .offset +
							   (uint8_t *)tfa->cnt);
					err = tfaContWriteFile(
						tfa, file, vstep_idx,
						TFA_MAX_VSTEP_MSG_MARKER);
				}
			}
		}

		if (tfa->verbose) {
			pr_debug(
				"---------- files new profile: %s (%d) ----------\n",
				tfaContGetString(tfa->cnt, &prof->name),
				prof_idx);
		}
	}

	/* write everything until end or the default section starts
	 * Start where we currently left */
	for (i = j; i < tfa_cnt_prof_nitems(prof); i++) {
		/* We only want to write the values before the default section when we switch profile */

		if (prof->list[i].type == dscDefault) {
			break;
		}

		switch (prof->list[i].type) {
		case dscFile:
		case dscPatch:
			/* For tiberius stereo 1 device does not have a dsp! */
			if (tfa->ext_dsp != 0) {
				file = (struct TfaFileDsc *)(prof->list[i].offset +
							(uint8_t *)tfa->cnt);
				err = tfaContWriteFile(
					tfa, file, vstep_idx,
					TFA_MAX_VSTEP_MSG_MARKER);
			}
			break;
		case dscSetInputSelect:
		case dscSetOutputSelect:
		case dscSetProgramConfig:
		case dscSetLagW:
		case dscSetGains:
		case dscSetvBatFactors:
		case dscSetSensesCal:
		case dscSetSensesDelay:
		case dscSetMBDrc:
		case dscSetFwkUseCase:
		case dscSetVddpConfig:
			/* For tiberius stereo 1 device does not have a dsp! */
			if (tfa->ext_dsp != 0) {
				create_dsp_buffer_msg(
					tfa,
					(struct TfaMsg *)(prof->list[i].offset +
						     (char *)tfa->cnt),
					buffer, &size);
				err = tfa_dsp_msg(tfa, size, buffer);

				if (tfa->verbose) {
					pr_debug(
						"command: %s=0x%02x%02x%02x\n",
						tfaContGetCommandString(
							prof->list[i].type),
						(unsigned char)buffer[0],
						(unsigned char)buffer[1],
						(unsigned char)buffer[2]);
				}
			}
			break;
		case dscCmd:
			/* For tiberius stereo 1 device does not have a dsp! */
			if (tfa->ext_dsp != 0) {
				size = *(uint16_t *)(prof->list[i].offset +
						     (char *)tfa->cnt);
				err = tfa_dsp_msg(tfa, size,
						  prof->list[i].offset + 2 +
							  (char *)tfa->cnt);
				if (tfa->verbose) {
					const char *cmd_id =
						prof->list[i].offset + 2 +
						(char *)tfa->cnt;
					pr_debug(
						"Writing cmd=0x%02x%02x%02x\n",
						(uint8_t)cmd_id[0],
						(uint8_t)cmd_id[1],
						(uint8_t)cmd_id[2]);
				}
			}
			break;
		default:
			/* This allows us to write bitfield, registers or xmem after files */
			if (tfaContWriteItem(tfa, &prof->list[i]) !=
			    tfa_error_ok) {
				return tfa_error_bad_param;
			}
			break;
		}

		if (err != tfa_error_ok) {
			return err;
		}
	}

	if (prof->group != previous_prof->group || prof->group == 0) {
		if (TFA_GET_BF(tfa, REFCKSEL) == 0) {
			/* set SBSL to go to operation mode */
			TFA_SET_BF_VOLATILE(tfa, SBSL, 1);
		}
	}

	return err;
}

/*
 *	process only vstep in the profilelist
 *
 */
enum tfa_error tfaContWriteFilesVstep(struct tfa_device *tfa, int prof_idx,
					  int vstep_idx)
{
	struct TfaProfileList *prof =
		tfaContGetDevProfList(tfa->cnt, tfa->dev_idx, prof_idx);
	unsigned int i;
	struct TfaFileDsc *file;
	struct TfaHeader *hdr;
	enum TfaHeaderType type;
	enum tfa_error err = tfa_error_ok;

	if (!prof)
		return tfa_error_bad_param;

	/* write vstep file only! */
	for (i = 0; i < tfa_cnt_prof_nitems(prof); i++) {
		if (prof->list[i].type == dscFile) {
			file = (struct TfaFileDsc *)(prof->list[i].offset +
						(uint8_t *)tfa->cnt);
			hdr = (struct TfaHeader *)file->data;
			type = (enum TfaHeaderType)hdr->id;

			switch (type) {
			case volstepHdr:
				if (tfaContWriteFile(tfa, file, vstep_idx,
						     TFA_MAX_VSTEP_MSG_MARKER))
					return tfa_error_bad_param;
				break;
			default:
				break;
			}
		}
	}

	return err;
}

char *tfaContGetString(struct TfaContainer *cnt, struct TfaDescPtr *dsc)
{
	if (dsc->type != dscString)
		return "Undefined string";

	return dsc->offset + (char *)cnt;
}

char *tfaContGetCommandString(uint32_t type)
{
	if (type == dscSetInputSelect)
		return "SetInputSelector";
	else if (type == dscSetOutputSelect)
		return "SetOutputSelector";
	else if (type == dscSetProgramConfig)
		return "SetProgramConfig";
	else if (type == dscSetLagW)
		return "SetLagW";
	else if (type == dscSetGains)
		return "SetGains";
	else if (type == dscSetvBatFactors)
		return "SetvBatFactors";
	else if (type == dscSetSensesCal)
		return "SetSensesCal";
	else if (type == dscSetSensesDelay)
		return "SetSensesDelay";
	else if (type == dscSetMBDrc)
		return "SetMBDrc";
	else if (type == dscSetFwkUseCase)
		return "SetFwkUseCase";
	else if (type == dscSetVddpConfig)
		return "SetVddpConfig";
	else if (type == dscFilter)
		return "filter";
	else
		return "Undefined string";
}

/*
 * Get the name of the device at a certain index in the container file
 *	return device name
 */
char *tfaContDeviceName(struct TfaContainer *cnt, int dev_idx)
{
	struct TfaDeviceList *dev;

	dev = tfaContDevice(cnt, dev_idx);
	if (dev == NULL)
		return "!ERROR!";

	return tfaContGetString(cnt, &dev->name);
}

/*
 * Get the application name from the container file application field
 * note that the input stringbuffer should be sizeof(application field)+1
 *
 */
int tfa_cnt_get_app_name(struct tfa_device *tfa, char *name)
{
	unsigned int i;
	int len = 0;

	for (i = 0; i < sizeof(tfa->cnt->application); i++) {
		if (isalnum(tfa->cnt->application[i])) /* copy char if valid */
			name[len++] = tfa->cnt->application[i];
		if (tfa->cnt->application[i] == '\0')
			break;
	}
	name[len++] = '\0';

	return len;
}

/*
 * Get the name of the profile at certain index for a device in the container file
 *	return profile name
 */
char *tfaContProfileName(struct TfaContainer *cnt, int dev_idx, int prof_idx)
{
	struct TfaProfileList *prof = NULL;

	/* the Nth profiles for this device */
	prof = tfaContGetDevProfList(cnt, dev_idx, prof_idx);

	/* If the index is out of bound */
	if (prof == NULL)
		return "NONE";

	return tfaContGetString(cnt, &prof->name);
}

/*
 * return 1st profile list
 */
struct TfaProfileList *tfaContGet1stProfList(struct TfaContainer *cont)
{
	struct TfaProfileList *prof;
	uint8_t *b = (uint8_t *)cont;

	int maxdev = 0;
	struct TfaDeviceList *dev;

/* get nr of devlists */
	maxdev = cont->ndev;
/* get last devlist */
	dev = tfaContGetDevList(cont, maxdev - 1);
	if (dev == NULL)
		return NULL;
/* the 1st profile starts after the last device list */
	b = (uint8_t *)dev + sizeof(struct TfaDeviceList) +
	    dev->length * (sizeof(struct TfaDescPtr));
	prof = (struct TfaProfileList *)b;
	return prof;
}

/*
 * return 1st livedata list
 */
struct TfaLiveDataList *tfaContGet1stLiveDataList(struct TfaContainer *cont)
{
	struct TfaLiveDataList *ldata;
	struct TfaProfileList *prof;
	struct TfaDeviceList *dev;
	uint8_t *b = (uint8_t *)cont;
	int maxdev, maxprof;

/* get nr of devlists+1 */
	maxdev = cont->ndev;
/* get nr of proflists */
	maxprof = cont->nprof;

/* get last devlist */
	dev = tfaContGetDevList(cont, maxdev - 1);
/* the 1st livedata starts after the last device list */
	b = (uint8_t *)dev + sizeof(struct TfaDeviceList) +
	    dev->length * (sizeof(struct TfaDescPtr));

	while (maxprof != 0) {
/* get last proflist */
		prof = (struct TfaProfileList *)b;
		b += sizeof(struct TfaProfileList) +
		     ((prof->length - 1) * (sizeof(struct TfaDescPtr)));
		maxprof--;
	}

	/* Else the marker falls off */
	b += 4; /* bytes */

	ldata = (struct TfaLiveDataList *)b;
	return ldata;
}

/*
 * return the device list pointer
 */
struct TfaDeviceList *tfaContDevice(struct TfaContainer *cnt, int dev_idx)
{
	return tfaContGetDevList(cnt, dev_idx);
}

/*
 * return the next profile:
 *	- assume that all profiles are adjacent
 *	- calculate the total length of the input
 *	- the input profile + its length is the next profile
 */
struct TfaProfileList *tfaContNextProfile(struct TfaProfileList *prof)
{
	uint8_t *this, *next; /* byte pointers for byte pointer arithmetic */
	struct TfaProfileList *nextprof;
	int listlength; /* total length of list in bytes */

	if (prof == NULL)
		return NULL;

	if (prof->ID != TFA_PROFID)
		return NULL; /* invalid input */

	this = (uint8_t *)prof;
	/* nr of items in the list, length includes name dsc so - 1*/
	listlength = (prof->length - 1) * sizeof(struct TfaDescPtr);
	/* the sizeof(struct TfaProfileList) includes the list[0] length */
	next = this + listlength +
	       sizeof(struct TfaProfileList); /* - sizeof(struct TfaDescPtr); */
	nextprof = (struct TfaProfileList *)next;

	if (nextprof->ID != TFA_PROFID)
		return NULL;

	return nextprof;
}

/*
 * return the next livedata
 */
struct TfaLiveDataList *tfaContNextLiveData(struct TfaLiveDataList *livedata)
{
	struct TfaLiveDataList *nextlivedata =
		(struct TfaLiveDataList *)((char *)livedata +
				      (livedata->length * 4) +
				      sizeof(struct TfaLiveDataList) - 4);

	if (nextlivedata->ID == TFA_LIVEDATAID)
		return nextlivedata;

	return NULL;
}

/*
 * check CRC for container
 *	CRC is calculated over the bytes following the CRC field
 *
 *	return non zero value on error
 */
int tfaContCrcCheckContainer(struct TfaContainer *cont)
{
	uint8_t *base;
	size_t size;
	uint32_t crc;

	base = (uint8_t *)&cont->CRC +
	       4; /* ptr to bytes following the CRC field */
	size = (size_t)(cont->size -
			(base -
			 (uint8_t *)
				 cont)); /* nr of bytes following the CRC field */
	crc = ~crc32_le(~0u, base, size);

	return crc != cont->CRC;
}

static void get_all_features_from_cnt(struct tfa_device *tfa,
				      int *hw_feature_register,
				      int sw_feature_register[2])
{
	struct TfaFeatures *features;
	int i;

	struct TfaDeviceList *dev = tfaContDevice(tfa->cnt, tfa->dev_idx);

	/* Init values in case no keyword is defined in cnt file: */
	*hw_feature_register = -1;
	sw_feature_register[0] = -1;
	sw_feature_register[1] = -1;

	if (dev == NULL)
		return;

/* process the device list */
	for (i = 0; i < dev->length; i++) {
		if (dev->list[i].type == dscFeatures) {
			features = (struct TfaFeatures *)(dev->list[i].offset +
						     (uint8_t *)tfa->cnt);
			*hw_feature_register = features->value[0];
			sw_feature_register[0] = features->value[1];
			sw_feature_register[1] = features->value[2];
			break;
		}
	}
}

/* wrapper function */
void tfa_get_hw_features_from_cnt(struct tfa_device *tfa,
				  int *hw_feature_register)
{
	int sw_feature_register[2];

	get_all_features_from_cnt(tfa, hw_feature_register,
				  sw_feature_register);
}

/* wrapper function */
void tfa_get_sw_features_from_cnt(struct tfa_device *tfa,
				  int sw_feature_register[2])
{
	int hw_feature_register;

	get_all_features_from_cnt(tfa, &hw_feature_register,
				  sw_feature_register);
}

enum tfa_error tfa_set_filters(struct tfa_device *tfa, int prof_idx)
{
	enum tfa_error err = tfa_error_ok;
	struct TfaProfileList *prof =
		tfaContGetDevProfList(tfa->cnt, tfa->dev_idx, prof_idx);
	unsigned int i;

	if (!prof)
		return tfa_error_bad_param;

	/* If we are in powerdown there is no need to set filters */
	if (TFA_GET_BF(tfa, PWDN) == 1)
		return tfa_error_ok;

	/* loop the profile to find filter settings */
	for (i = 0; i < tfa_cnt_prof_nitems(prof); i++) {
		/* We only want to write the values before the default section */
		if (prof->list[i].type == dscDefault)
			break;

		/* write all filter settings */
		if (prof->list[i].type == dscFilter) {
			if (tfaContWriteItem(tfa, &prof->list[i]) !=
			    tfa_error_ok)
				return err;
		}
	}

	return err;
}

int tfa_tib_dsp_msgmulti(struct tfa_device *tfa, int length, const char *buffer)
{
	uint8_t *buf = (uint8_t *)buffer;
	static DEFINE_MUTEX(blob_lock);
	static uint8_t *blob, *blobptr;
	static int total;
	int post_len = 0;
	int ret;

	/* checks for 24b_BE or 32_LE */
	int len_word_in_bytes = (tfa->convert_dsp32) ? 4 : 3;
	/* TODO: get rid of these magic constants max size should depend on the tfa device type */
	int tfadsp_max_msg_size = (tfa->convert_dsp32) ? 5336 : 4000;

	mutex_lock(&blob_lock);

	/* No data found*/
	if (length == -1 && blob == NULL) {
		ret = -1;
		goto out;
	}

	if (length == -1) {
		int i;
		/* set last length field to zero */
		for (i = total; i < (total + len_word_in_bytes); i++)
			blob[i] = 0;
		total += len_word_in_bytes;
		memcpy(buf, blob, total);

		ret = total;
		kfree(blob);
		blob = NULL;
		total = 0;
		goto out;
	}

	if (blob == NULL) {
		if (tfa->verbose)
			pr_debug("%s, Creating the multi-message\n",
				 __func__);

		blob = kmalloc(tfadsp_max_msg_size, GFP_KERNEL);
		if (!blob) {
			ret = -1;
			goto out;
		}
		/* add command ID for multi-msg = 0x008015 */
		if (tfa->convert_dsp32) {
			blob[0] = 0x15;
			blob[1] = 0x80;
			blob[2] = 0x0;
			blob[3] = 0x0;
		} else {
			blob[0] = 0x0;
			blob[1] = 0x80;
			blob[2] = 0x15;
		}
		blobptr = blob;
		blobptr += len_word_in_bytes;
		total = len_word_in_bytes;
	}

	if (tfa->verbose)
		pr_debug("%s, id:0x%02x%02x%02x, length:%d\n", __func__,
			 buf[0], buf[1], buf[2], length);

	/* check total message size after concatenation */
	post_len = total + length + (2 * len_word_in_bytes);
	if (post_len > tfadsp_max_msg_size) {
		ret = tfa_error_buffer_too_small;
		goto out;
	}

	/* add length field (length in words) to the multi message */
	if (tfa->convert_dsp32) {
		*blobptr++ = (uint8_t)((length / len_word_in_bytes) &
				       0xff); /* lsb */
		*blobptr++ =
			(uint8_t)(((length / len_word_in_bytes) & 0xff00) >>
				  8); /* msb */
		*blobptr++ = 0x0;
		*blobptr++ = 0x0;
	} else {
		*blobptr++ = 0x0;
		*blobptr++ =
			(uint8_t)(((length / len_word_in_bytes) & 0xff00) >>
				  8); /* msb */
		*blobptr++ = (uint8_t)((length / len_word_in_bytes) &
				       0xff); /* lsb */
	}
	memcpy(blobptr, buf, length);
	blobptr += length;
	total += (length + len_word_in_bytes);

	/* SetRe25 message is always the last message of the multi-msg */
	if (tfa->convert_dsp32) {
		if (buf[1] == 0x81 && buf[0] == SB_PARAM_SET_RE25C)
			ret = 1; /* 1 means last message is done! */
		else
			ret = 0;
	} else {
		if (buf[1] == 0x81 && buf[2] == SB_PARAM_SET_RE25C)
			ret = 1; /* 1 means last message is done! */
		else
			ret = 0;
	}

out:
	mutex_unlock(&blob_lock);
	return ret;
}
