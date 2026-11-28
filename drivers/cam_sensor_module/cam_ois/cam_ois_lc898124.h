/* SPDX-License-Identifier: GPL-2.0-only */
#ifndef _CAM_OIS_LC898124_H_
#define _CAM_OIS_LC898124_H_

#include "cam_ois_dev.h"

int cam_ois_lc898124_download_fw(struct cam_ois_ctrl_t *o_ctrl);
bool cam_ois_lc898124_wait_ready(struct cam_ois_ctrl_t *o_ctrl);

#endif /* _CAM_OIS_LC898124_H_ */
