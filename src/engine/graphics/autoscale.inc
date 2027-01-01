/* internal render scale and periodic frame-time logging. */
static int gfx_auto_scale = 1;
/* rendering is permanently msaa. backends read this at a safe frame boundary. */
static int gfx_quality_mode = 1;
/* an env-locked pixel scale survives quality applies and window resets. */
static int gfx_scale_forced;

int ds_graphics_pixel_scale(void) { return gfx_auto_scale; }

void ds_graphics_set_quality_mode(int mode) {
    (void)mode;
    gfx_quality_mode = 1;
    /* a forced pixel scale (env lock) survives settings applies. */
    if (!gfx_scale_forced)
        gfx_auto_scale = 1;
}

int ds_graphics_quality_mode(void) { return gfx_quality_mode; }

/* adaptive internal resolution is opt-in: only the pc software backend
 * enables it (the vulkan path keeps its fixed scale). */
static int gfx_autoscale_on;

void ds_graphics_autoscale_enable(int on) {
    gfx_autoscale_on = on ? 1 : 0;
    if (!on)
        gfx_auto_scale = 1;
}

void ds_graphics_force_pixel_scale(int scale) {
    if (scale < 1)
        scale = 1;
    if (scale > 4)
        scale = 4;
    gfx_auto_scale = scale;
    gfx_scale_forced = 1;
}

#define GFX_REPORT_SEC 5.0

static double gfx_report_acc;
static int gfx_report_frames;

static void gfx_autoscale_new_window(void) {
    if (!gfx_scale_forced)
        gfx_auto_scale = 1;
    gfx_report_acc = 0;
    gfx_report_frames = 0;
}

static void gfx_autoscale_reset(void) { gfx_autoscale_new_window(); }

void ds_graphics_report_frame_interval(double sec) {
    /* ignore paused or invalid frame intervals. */
    if (!(sec > 0.0) || sec > 0.25)
        return;
    gfx_report_acc += sec;
    gfx_report_frames++;
    if (gfx_report_acc < GFX_REPORT_SEC)
        return;
    ds_log("graphics: %.1f fps, frame %.1f ms, internal 1/%d, present %s, swapchain %ux%u, recreates %u",
           (double)gfx_report_frames / gfx_report_acc, 1000.0 * gfx_report_acc / (double)gfx_report_frames,
           gfx_auto_scale, ds_vk_present_mode_name(vk_sw_present_mode), (unsigned)vk_sw_extent.width,
           (unsigned)vk_sw_extent.height, vk_sw_recreates);
    if (gfx_autoscale_on) {
        /* cpu rasterizer: trade sharpness for pixels when frames run long,
         * and hand resolution back when the machine copes easily. */
        double avg_ms = 1000.0 * gfx_report_acc / (double)gfx_report_frames;
        int before = gfx_auto_scale;
        if (avg_ms > 20.0 && gfx_auto_scale < 3)
            gfx_auto_scale++;
        else if (avg_ms < 5.0 && gfx_auto_scale > 1)
            gfx_auto_scale--;
        if (gfx_auto_scale != before)
            ds_log("graphics: internal scale 1/%d (avg %.1f ms)", gfx_auto_scale, avg_ms);
    }
    gfx_report_acc = 0;
    gfx_report_frames = 0;
}
