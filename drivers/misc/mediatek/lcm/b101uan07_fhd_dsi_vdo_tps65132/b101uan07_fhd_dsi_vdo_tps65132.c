// SPDX-License-Identifier: GPL-2.0
/*
 * MEDION X1030X B101UAN07 panel port.
 * The initialization table and DSI parameters are from the GPL BQ Aquaris M10
 * B101UAN07 driver (aquaris-M10-FHD_2.x). GPIO glue follows this MT6753 BSP's
 * B080UAN01 driver and the X1030X DT properties verified from the stock DTB.
 */
#ifndef BUILD_LK
#include <linux/string.h>
#include <linux/gpio.h>
#include <linux/of.h>
#include <linux/of_gpio.h>
#include <linux/pinctrl/consumer.h>
#endif

#ifdef BUILD_LK
#include <platform/mt_gpio.h>
#include <platform/mt_pmic.h>
#include <platform/mt_i2c.h>
#include <platform/upmu_common.h>
#include "ddp_hal.h"
#else
#endif

#include "lcm_drv.h"
#include "b101uan07_fhd_dsi_vdo_tps65132.h"

#define FRAME_WIDTH	(1200)
#define FRAME_HEIGHT	(1920)

#define REGFLAG_DELAY	0xFE
#define REGFLAG_END_OF_TABLE	0xFF

struct LCM_setting_table {
	unsigned int cmd;
	unsigned char count;
	unsigned char para_list[64];
};

#define LCM_DSI_CMD_MODE	0

unsigned int GPIO_LCD_PWR_EN;
unsigned int GPIO_LCD_RST_EN;
static unsigned int GPIO_LCM_BIAS_ENP;
static int lcm_gpio_ready;

int b101_lcm_request_gpio_control(void)
{
	struct device_node *node;
	int ret;

	if (lcm_gpio_ready)
		return 0;

	node = of_find_compatible_node(NULL, NULL,
				       "mediatek,mt6753p1_64-lcm");
	if (!node)
		return -ENODEV;

	GPIO_LCD_PWR_EN = of_get_named_gpio(node, "gpio_lcm_pwr_en", 0);
	GPIO_LCD_RST_EN = of_get_named_gpio(node, "gpio_lcm_rst_en", 0);
	GPIO_LCM_BIAS_ENP = of_get_named_gpio(node, "lcm_bias_enp_gpio", 0);
	of_node_put(node);

	if (!gpio_is_valid(GPIO_LCD_PWR_EN) || !gpio_is_valid(GPIO_LCD_RST_EN) ||
	    !gpio_is_valid(GPIO_LCM_BIAS_ENP))
		return -EINVAL;

	ret = gpio_request(GPIO_LCD_PWR_EN, "GPIO_LCD_PWR_EN");
	if (ret)
		return ret;
	ret = gpio_request(GPIO_LCD_RST_EN, "GPIO_LCD_RST_EN");
	if (ret) {
		gpio_free(GPIO_LCD_PWR_EN);
		return ret;
	}
	ret = gpio_request(GPIO_LCM_BIAS_ENP, "LCM_BIAS_ENP");
	if (ret) {
		gpio_free(GPIO_LCD_RST_EN);
		gpio_free(GPIO_LCD_PWR_EN);
		return ret;
	}

	lcm_gpio_ready = 1;
	pr_info("[LCM] B101 GPIO power=%u reset=%u bias=%u\n",
		GPIO_LCD_PWR_EN, GPIO_LCD_RST_EN, GPIO_LCM_BIAS_ENP);
	return 0;
}

/* ---------------------------------------------------------------------------
 *  Local Variables
   --------------------------------------------------------------------------- */
static LCM_UTIL_FUNCS lcm_util = {0};

#define GPIO_OUT_ONE  1
#define GPIO_OUT_ZERO 0

#define SET_RESET_PIN(v)	(lcm_util.set_reset_pin((v)))

#define UDELAY(n) (lcm_util.udelay(n))
#define MDELAY(n) (lcm_util.mdelay(n))
/* ---------------------------------------
   Local Functions
 ---------------------------------------*/
#define dsi_set_cmdq(pdata, queue_size, force_update)	lcm_util.dsi_set_cmdq(pdata, queue_size, force_update)

static struct LCM_setting_table lcm_initialization_setting[] = {
    {0x8F, 1, {0xA5}},
    {REGFLAG_DELAY, 10, {0}},
    {0x01, 0, {0}},
    {REGFLAG_DELAY, 30, {0}},
    {0x8F, 1, {0xA5}},
    {REGFLAG_DELAY, 10, {0}},
    {0xC0, 1, {0x01}}, {0xC1, 1, {0xA0}}, {0xC2, 1, {0x40}},
    {0xC3, 1, {0x0C}}, {0xC4, 1, {0x01}}, {0xC5, 1, {0x21}},
    {0xC6, 1, {0x29}}, {0xC7, 1, {0x49}}, {0xC8, 1, {0xF0}},
    {0xC9, 1, {0x00}}, {0xCA, 1, {0x18}}, {0xCB, 1, {0x0C}},
    {0xCC, 1, {0x01}}, {0xCD, 1, {0x7C}}, {0xCE, 1, {0xC0}},
    {0xCF, 1, {0x00}}, {0xD0, 1, {0x01}}, {0xD1, 1, {0x44}},
    {0xD2, 1, {0x01}}, {0xD3, 1, {0x44}}, {0xD4, 1, {0x18}},
    {0xD5, 1, {0x0C}}, {0xD6, 1, {0x01}}, {0xD7, 1, {0x04}},
    {0xD8, 1, {0x00}}, {0xD9, 1, {0x09}}, {0xDA, 1, {0x03}},
    {0xDB, 1, {0x61}}, {0xDC, 1, {0x02}}, {0xDD, 1, {0x02}},
    {0xDE, 1, {0x02}}, {0xDF, 1, {0x00}}, {0x83, 1, {0xAA}},
    {0x84, 1, {0x11}}, {0xA9, 1, {0x4B}}, {0x83, 1, {0x00}},
    {0x84, 1, {0x00}}, {0x11, 0, {0}}, {REGFLAG_DELAY, 120, {0}},
    {0x29, 0, {0}}, {REGFLAG_DELAY, 120, {0}},
    {REGFLAG_END_OF_TABLE, 0, {0}},
};

static void push_table(struct LCM_setting_table *table, unsigned int count)
{
    unsigned int i;

    for (i = 0; i < count; ++i) {
        switch (table[i].cmd) {
        case REGFLAG_DELAY:
            MDELAY(table[i].count);
            break;
        case REGFLAG_END_OF_TABLE:
            return;
        default:
            lcm_util.dsi_set_cmdq_V2(table[i].cmd, table[i].count,
                                     table[i].para_list, 1);
            break;
        }
    }
}

static void lcm_init_register(void)
{
    push_table(lcm_initialization_setting,
               (sizeof(lcm_initialization_setting) / sizeof(lcm_initialization_setting[0])));
}


static void lcm_set_gpio_output(unsigned int GPIO, unsigned int output)
{
	gpio_direction_output(GPIO, output);
	gpio_set_value(GPIO, output);
}

static void lcd_poweron(unsigned char enabled)
{
	if (!lcm_gpio_ready)
		return;

	if (enabled > 0) {
		pr_debug("[Kernel/LCM] lcm_resume_power() enter\n");
		lcm_set_gpio_output(GPIO_LCD_PWR_EN, GPIO_OUT_ONE);
	} else {
		pr_debug("[Kernel/LCM] lcm_suspend_power() enter\n");
		lcm_set_gpio_output(GPIO_LCD_PWR_EN, GPIO_OUT_ZERO);
	}
}

static void lcd_reset(unsigned char enabled)
{
	if (!lcm_gpio_ready)
		return;

	if (enabled > 0)
		lcm_set_gpio_output(GPIO_LCD_RST_EN, GPIO_OUT_ONE);
	else
		lcm_set_gpio_output(GPIO_LCD_RST_EN, GPIO_OUT_ZERO);
}

/* ---------------------------------------------------------------------------
 *  LCM Driver Implementations
 --------------------------------------------------------------------------- */
static void lcm_set_util_funcs(const LCM_UTIL_FUNCS *util)
{
	memcpy(&lcm_util, util, sizeof(LCM_UTIL_FUNCS));
}
static void lcm_get_params(LCM_PARAMS *params)
{
    memset(params, 0, sizeof(*params));
    params->type = LCM_TYPE_DSI;
    params->width = FRAME_WIDTH;
    params->height = FRAME_HEIGHT;
    params->dsi.mode = BURST_VDO_MODE;
    params->dsi.LANE_NUM = LCM_FOUR_LANE;
    params->dsi.data_format.format = LCM_DSI_FORMAT_RGB888;
    params->dsi.PS = LCM_PACKED_PS_24BIT_RGB888;
    params->dsi.vertical_sync_active = 5;
    params->dsi.vertical_backporch = 2;
    params->dsi.vertical_frontporch = 13;
    params->dsi.vertical_active_line = FRAME_HEIGHT;
    params->dsi.horizontal_sync_active = 16;
    params->dsi.horizontal_backporch = 8;
    params->dsi.horizontal_frontporch = 116;
    params->dsi.horizontal_active_pixel = FRAME_WIDTH;
    params->dsi.PLL_CLOCK = 460;
    params->physical_width = 135;
    params->physical_height = 217;
}


static void lcm_init(void)
{
	if (b101_lcm_request_gpio_control()) {
		pr_err("[LCM] B101 panel GPIO request failed\n");
		return;
	}

	lcd_reset(0);
	lcd_poweron(1);
	MDELAY(40);
	gpio_direction_output(GPIO_LCM_BIAS_ENP, 1);
	gpio_set_value(GPIO_LCM_BIAS_ENP, 1);
	MDELAY(20);
	lcd_reset(1);
	MDELAY(40);
	lcd_reset(0);
	MDELAY(15);
	lcd_reset(1);
	MDELAY(10);

	pr_info("[LCM] B101 init table start\n");
	lcm_init_register();
}

static void lcm_suspend(void)
{
	unsigned int data_array[16];

	data_array[0] = 0x00280500;
	dsi_set_cmdq(data_array, 1, 1);
	MDELAY(5);

	data_array[0] = 0x00100500;
	dsi_set_cmdq(data_array, 1, 1);
	MDELAY(5);

	if (!lcm_gpio_ready && b101_lcm_request_gpio_control())
		return;
	lcd_reset(0);
	gpio_direction_output(GPIO_LCM_BIAS_ENP, 0);
	gpio_set_value(GPIO_LCM_BIAS_ENP, 0);
	lcd_poweron(0);
	MDELAY(10);
}

static void lcm_resume(void)
{
	lcm_init();
}

LCM_DRIVER b101uan07_fhd_dsi_vdo_tps65132_lcm_drv = {
	.name			= "b101uan07_fhd_dsi_vdo_tps65132",
	.set_util_funcs = lcm_set_util_funcs,
	.get_params     = lcm_get_params,
	.init           = lcm_init,
	.suspend        = lcm_suspend,
	.resume         = lcm_resume,
};
