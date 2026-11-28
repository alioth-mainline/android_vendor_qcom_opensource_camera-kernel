// SPDX-License-Identifier: GPL-2.0-only
/*
 * OnSemi LC898124EP3 OIS firmware download wrapper for OnePlus 8T (kebab).
 * Adapted from stock OnePlus 8T camera-oplus onsemi_fw/fw_download_interface.c.
 */

#include <linux/delay.h>
#include <linux/ktime.h>
#include <linux/mutex.h>
#include <linux/slab.h>
#include <linux/string.h>

#include "cam_ois_lc898124.h"
#include "cam_debug_util.h"
#include "cam_sensor_io.h"
#include "onsemi_fw/LC898124/Ois.h"

#define LC898124_MAX_BURST_BYTES 128

extern unsigned char SelectDownload(uint8_t GyroSelect, uint8_t ActSelect,
	uint8_t MasterSlave, uint8_t FWType);

static DEFINE_MUTEX(lc898124_ois_mutex);
static struct cam_ois_ctrl_t *lc898124_active_ctrl;

void WitTim(unsigned short time)
{
	msleep(time);
}

void CntRd(unsigned int addr, void *data, unsigned short size)
{
	struct cam_ois_ctrl_t *o_ctrl = lc898124_active_ctrl;
	int i, rc;

	if (!o_ctrl || !data || !size)
		return;

	for (i = 0; i < 3; i++) {
		rc = camera_io_dev_read_seq(&o_ctrl->io_master_info,
			addr, (uint8_t *)data,
			CAMERA_SENSOR_I2C_TYPE_WORD,
			CAMERA_SENSOR_I2C_TYPE_BYTE,
			size);
		if (rc >= 0)
			return;
		CAM_ERR(CAM_OIS, "LC898124 CntRd 0x%04x failed rc=%d retry=%d",
			addr, rc, i + 1);
	}
}

void CntWrt(void *register_data, unsigned short size)
{
	struct cam_ois_ctrl_t *o_ctrl = lc898124_active_ctrl;
	uint8_t *data = (uint8_t *)register_data;
	struct cam_sensor_i2c_reg_array *reg_arr;
	struct cam_sensor_i2c_reg_setting i2c_write;
	int reg_data_cnt, i, rc;

	if (!o_ctrl || !data || size < 2 || size > LC898124_MAX_BURST_BYTES) {
		CAM_ERR(CAM_OIS, "LC898124 CntWrt invalid args size=%u", size);
		return;
	}

	reg_data_cnt = size - 1;
	reg_arr = kcalloc(reg_data_cnt, sizeof(*reg_arr), GFP_KERNEL);
	if (!reg_arr)
		return;

	reg_arr[0].reg_addr = data[0];
	reg_arr[0].reg_data = data[1];
	for (i = 1; i < reg_data_cnt; i++)
		reg_arr[i].reg_data = data[i + 1];

	i2c_write.reg_setting = reg_arr;
	i2c_write.size = reg_data_cnt;
	i2c_write.addr_type = CAMERA_SENSOR_I2C_TYPE_BYTE;
	i2c_write.data_type = CAMERA_SENSOR_I2C_TYPE_BYTE;
	i2c_write.delay = 0;

	for (i = 0; i < 3; i++) {
		rc = camera_io_dev_write_continuous(&o_ctrl->io_master_info,
			&i2c_write, 1);
		if (rc >= 0)
			break;
		CAM_ERR(CAM_OIS, "LC898124 CntWrt failed rc=%d retry=%d",
			rc, i + 1);
	}

	kfree(reg_arr);
}

static int lc898124_ram_write32(struct cam_ois_ctrl_t *o_ctrl,
	uint32_t addr, uint32_t data)
{
	struct cam_sensor_i2c_reg_array reg_setting = {
		.reg_addr = addr,
		.reg_data = data,
		.delay = 0,
		.data_mask = 0,
	};
	struct cam_sensor_i2c_reg_setting i2c_write = {
		.reg_setting = &reg_setting,
		.size = 1,
		.addr_type = CAMERA_SENSOR_I2C_TYPE_WORD,
		.data_type = CAMERA_SENSOR_I2C_TYPE_DWORD,
		.delay = 0,
	};
	int i, rc = -EINVAL;

	if (!o_ctrl)
		return -EINVAL;

	for (i = 0; i < 3; i++) {
		rc = camera_io_dev_write(&o_ctrl->io_master_info, &i2c_write);
		if (rc >= 0)
			return rc;
		CAM_ERR(CAM_OIS, "LC898124 write 0x%04x failed rc=%d retry=%d",
			addr, rc, i + 1);
	}
	return rc;
}

static int lc898124_ram_read32(struct cam_ois_ctrl_t *o_ctrl,
	uint32_t addr, uint32_t *data)
{
	int i, rc = -EINVAL;

	if (!o_ctrl || !data)
		return -EINVAL;

	for (i = 0; i < 3; i++) {
		rc = camera_io_dev_read(&o_ctrl->io_master_info, addr, data,
			CAMERA_SENSOR_I2C_TYPE_WORD,
			CAMERA_SENSOR_I2C_TYPE_DWORD);
		if (rc >= 0)
			return rc;
		CAM_ERR(CAM_OIS, "LC898124 read 0x%04x failed rc=%d retry=%d",
			addr, rc, i + 1);
	}
	return rc;
}

void RamWrite32A(unsigned short addr, int data)
{
	lc898124_ram_write32(lc898124_active_ctrl, addr, (uint32_t)data);
}

void RamRead32A(unsigned short addr, void *data)
{
	lc898124_ram_read32(lc898124_active_ctrl, addr, (uint32_t *)data);
}

static void lc898124_set_gyro_accel_coef(struct cam_ois_ctrl_t *o_ctrl)
{
	CAM_INFO(CAM_OIS, "LC898124 SetGyroAccelCoef act=0x%x gyro_pos=0x%x",
		o_ctrl->ois_actuator_vendor, o_ctrl->ois_gyro_position);

	if (o_ctrl->ois_gyro_position == 3) {
		lc898124_ram_write32(o_ctrl, GCNV_XX, 0x00000000);
		lc898124_ram_write32(o_ctrl, GCNV_XY, 0x80000001);
		lc898124_ram_write32(o_ctrl, GCNV_YY, 0x00000000);
		lc898124_ram_write32(o_ctrl, GCNV_YX, 0x7FFFFFFF);
		lc898124_ram_write32(o_ctrl, GCNV_ZP, 0x7FFFFFFF);

		lc898124_ram_write32(o_ctrl, ACNV_XX, 0x00000000);
		lc898124_ram_write32(o_ctrl, ACNV_XY, 0x7FFFFFFF);
		lc898124_ram_write32(o_ctrl, ACNV_YY, 0x00000000);
		lc898124_ram_write32(o_ctrl, ACNV_YX, 0x7FFFFFFF);
		lc898124_ram_write32(o_ctrl, ACNV_ZP, 0x80000001);
	} else if (o_ctrl->ois_gyro_position == 2) {
		lc898124_ram_write32(o_ctrl, GCNV_XX, 0x00000000);
		lc898124_ram_write32(o_ctrl, GCNV_XY, 0x7FFFFFFF);
		lc898124_ram_write32(o_ctrl, GCNV_YY, 0x00000000);
		lc898124_ram_write32(o_ctrl, GCNV_YX, 0x7FFFFFFF);
		lc898124_ram_write32(o_ctrl, GCNV_ZP, 0x7FFFFFFF);

		lc898124_ram_write32(o_ctrl, ACNV_XX, 0x00000000);
		lc898124_ram_write32(o_ctrl, ACNV_XY, 0x7FFFFFFF);
		lc898124_ram_write32(o_ctrl, ACNV_YY, 0x00000000);
		lc898124_ram_write32(o_ctrl, ACNV_YX, 0x7FFFFFFF);
		lc898124_ram_write32(o_ctrl, ACNV_ZP, 0x80000001);
	} else if (o_ctrl->ois_gyro_position == 4) {
		lc898124_ram_write32(o_ctrl, GCNV_XX, 0x00000000);
		lc898124_ram_write32(o_ctrl, GCNV_XY, 0x80000001);
		lc898124_ram_write32(o_ctrl, GCNV_YY, 0x00000000);
		lc898124_ram_write32(o_ctrl, GCNV_YX, 0x80000001);
		lc898124_ram_write32(o_ctrl, GCNV_ZP, 0x7FFFFFFF);

		lc898124_ram_write32(o_ctrl, ACNV_XX, 0x00000000);
		lc898124_ram_write32(o_ctrl, ACNV_XY, 0x7FFFFFFF);
		lc898124_ram_write32(o_ctrl, ACNV_YY, 0x00000000);
		lc898124_ram_write32(o_ctrl, ACNV_YX, 0x7FFFFFFF);
		lc898124_ram_write32(o_ctrl, ACNV_ZP, 0x80000001);
	}
}

bool cam_ois_lc898124_wait_ready(struct cam_ois_ctrl_t *o_ctrl)
{
	uint32_t status = 0;
	int retry;

	if (!o_ctrl)
		return false;

	for (retry = 0; retry < 3; retry++) {
		if (lc898124_ram_read32(o_ctrl, 0xF100, &status) == 0 &&
		    status == 0)
			return true;
		msleep(10);
	}

	CAM_WARN(CAM_OIS, "LC898124 not ready (0xF100=0x%x)", status);
	return false;
}

int cam_ois_lc898124_download_fw(struct cam_ois_ctrl_t *o_ctrl)
{
	uint32_t val_x = 0, val_y = 0, spi_type = 0;
	unsigned char rc;
	ktime_t start_ns;
	s64 elapsed_ms;

	if (!o_ctrl)
		return -EINVAL;

	mutex_lock(&lc898124_ois_mutex);
	lc898124_active_ctrl = o_ctrl;

	if (o_ctrl->opcode.prog == 3) {
		o_ctrl->ois_gyro_vendor = 0;
		CAM_INFO(CAM_OIS, "LC898124 override gyro_vendor=0 (prog==3)");
	}

	start_ns = ktime_get();
	CAM_INFO(CAM_OIS,
		"LC898124 FW download: type=%u gyro=%u pos=%u mod=%u act=%u fw=%u",
		o_ctrl->ois_type, o_ctrl->ois_gyro_vendor,
		o_ctrl->ois_gyro_position, o_ctrl->ois_module_vendor,
		o_ctrl->ois_actuator_vendor, o_ctrl->ois_fw_flag);

	rc = SelectDownload(o_ctrl->ois_gyro_vendor,
		o_ctrl->ois_actuator_vendor,
		o_ctrl->ois_type,
		o_ctrl->ois_fw_flag);

	if (rc == 0) {
		lc898124_set_gyro_accel_coef(o_ctrl);
		lc898124_ram_write32(o_ctrl, 0xF000, 0x00000000);

		lc898124_ram_read32(o_ctrl, 0x061C, &val_x);
		lc898124_ram_read32(o_ctrl, 0x0620, &val_y);
		lc898124_ram_read32(o_ctrl, 0xF112, &spi_type);
		CAM_INFO(CAM_OIS,
			"LC898124 Gyro_X=0x%x Gyro_Y=0x%x spi_type=0x%x",
			val_x, val_y, spi_type);

		lc898124_ram_read32(o_ctrl, 0x82B8, &val_x);
		lc898124_ram_read32(o_ctrl, 0x8318, &val_y);
		CAM_INFO(CAM_OIS, "LC898124 Gyro_gain_X=0x%x Gyro_gain_Y=0x%x",
			val_x, val_y);

		if (o_ctrl->ois_type == CAM_OIS_MASTER) {
			lc898124_ram_write32(o_ctrl, 0x8970, 0x00000001);
			lc898124_ram_write32(o_ctrl, 0xF111, 0x00000001);
		}
	} else {
		CAM_ERR(CAM_OIS, "LC898124 SelectDownload failed rc=0x%02x", rc);
	}

	elapsed_ms = ktime_ms_delta(ktime_get(), start_ns);
	CAM_INFO(CAM_OIS, "LC898124 FW download done rc=0x%02x (%lld ms)",
		rc, elapsed_ms);

	lc898124_active_ctrl = NULL;
	mutex_unlock(&lc898124_ois_mutex);

	/* Match stock camera-oplus behavior: non-fatal so IMX586 still opens */
	return 0;
}
