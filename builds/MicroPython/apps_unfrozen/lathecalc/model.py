"""Mutable application state; replaced on every launch."""

from lathecalc import constants as C

class AppState:
    __slots__ = (
        "input_error", "sp_feed",
        "actual_vc", "time_seconds", "cutting_kw", "motor_power_kw", "tr_error",
        "calc_key", "wrap_key", "wrap_lines", "main_frame",
        "result_page",
        "render_screen",
        "active_tool_idx",
        "ar_angle",
        "ar_arc_len",
        "ar_chord",
        "ar_radius",
        "auto_rec_doc",
        "bc_diam",
        "bc_holes",
        "bc_results",
        "bc_rows",
        "current_screen",
        "cv_frac",
        "cv_inch",
        "cv_mm",
        "cv_unit",
        "cv_val",
        "dp_angle",
        "dp_diam",
        "dp_result",
        "feed_m_result",
        "gr_gears",
        "gr_pitch_cut",
        "gr_pitch_ls",
        "gr_results",
        "is_typing",
        "kb_force",
        "last_mode",
        "max_feed_i",
        "max_feed_m",
        "max_rpm_hobby",
        "max_rpm_indust",
        "motor_eff",
        "motor_kw_hobby",
        "motor_kw_indust",
        "pwr_result_str",
        "ra_as_ngrade",
        "ra_result_str",
        "rec_doc",
        "rpm_result",
        "scroll_pos",
        "sel_ar",
        "sel_bc",
        "sel_cv",
        "sel_dp",
        "sel_gr",
        "sel_main",
        "sel_opt",
        "sel_sp",
        "sel_tb_cat",
        "sel_tb_col",
        "sel_tb_item",
        "sel_td",
        "sel_th",
        "sel_tm",
        "sel_tp",
        "sel_tr",
        "sel_wr",
        "sel_wt",
        "sp_diam",
        "sp_rpm",
        "sp_vc",
        "td_diam",
        "td_pitch",
        "td_result",
        "text_lines",
        "th_diam",
        "th_infeed",
        "th_minor",
        "th_pitch",
        "th_type",
        "time_result",
        "tool_profiles",
        "tp_D",
        "tp_L",
        "tp_angle",
        "tp_d",
        "tr_A",
        "tr_B",
        "tr_C",
        "tr_ang_a",
        "tr_ang_b",
        "tr_mode",
        "tr_v1",
        "tr_v2",
        "ui_feed_m",
        "ui_left",
        "ui_max_doc",
        "ui_pwr",
        "ui_ra",
        "ui_res",
        "ui_right",
        "ui_rows",
        "ui_rpm",
        "ui_rpm_warn",
        "ui_time",
        "val_diam",
        "val_doc",
        "val_feed",
        "val_len",
        "val_pass",
        "val_proc",
        "val_type",
        "val_unit",
        "val_vc",
        "val_work",
        "warn_carbide_spd",
        "warn_coolant",
        "warn_high_feed",
        "warn_poor_finish",
        "warn_power_cap",
        "warn_rpm_cap",
        "wr_best",
        "wr_diam",
        "wr_pitch",
        "wr_result",
        "wr_type",
        "wr_wire",
        "wt_diam",
        "wt_len",
        "wt_matl",
        "wt_grade",
        "val_grade",
        "material_version",
        "material_return",
        "wt_result",
        "x",
        "y",
    )
    """Encapsulates all application variables to avoid global namespace pollution"""

    def __init__(self):
        self.input_error = ""
        self.val_grade = self.wt_grade = 0
        self.material_version = 1
        self.material_return = C.SCREEN_CALC
        self.sp_feed = 0.15
        self.actual_vc = self.time_seconds = self.cutting_kw = self.motor_power_kw = 0.0
        self.tr_error = ""
        self.last_mode = None
        self.calc_key = None
        self.wrap_key = None
        self.wrap_lines = None
        self.main_frame = None
        self.result_page = 0
        self.render_screen = -1
        self.current_screen = C.SCREEN_CALC
        self.sel_main = C.FIELD_UNIT
        self.sel_tb_col = 0
        self.sel_tb_cat = 0
        self.sel_tb_item = 0
        self.sel_tp = C.TP_D
        self.sel_th = C.TH_TYPE
        self.sel_cv = C.CV_UNIT
        self.sel_wr = C.WR_TYPE
        self.sel_wt = C.WT_MATL
        self.sel_sp = C.SP_DIAM
        self.sel_opt = C.OPT_FEED_CAP
        self.sel_tm = C.TM_SELECT
        self.sel_gr = C.GR_PITCH_CUT
        self.sel_bc = C.BC_DIAM
        self.sel_tr = C.TR_MODE
        self.sel_ar = C.AR_RADIUS
        self.sel_dp = C.DP_DIAM
        self.sel_td = C.TD_DIAM
        self.val_unit = C.UNIT_METRIC
        self.val_work = C.WORK_MILD
        self.val_type = C.TYPE_HOBBY
        self.val_proc = C.PROC_TURN
        self.val_pass = C.PASS_ROUGH
        self.val_diam = 20.0
        self.val_len = 50.0
        self.val_vc = 38.1  # C15 / 1015 HSS starting value; see materials.py.
        self.val_feed = 0.15
        self.val_doc = 1.0
        self.rpm_result = 0.0
        self.feed_m_result = 0.0
        self.time_result = "0m 0s"
        self.ra_result_str = ""
        self.pwr_result_str = ""
        self.rec_doc = ""
        self.warn_coolant = False
        self.warn_rpm_cap = False
        self.warn_carbide_spd = False
        self.warn_high_feed = False
        self.warn_poor_finish = False
        self.warn_power_cap = False
        self.max_feed_m = 300.0
        self.max_feed_i = 300.0 / 25.4
        self.max_rpm_hobby = 2500.0
        self.max_rpm_indust = 6000.0
        self.ra_as_ngrade = False
        self.auto_rec_doc = False
        self.motor_kw_hobby = 0.5
        self.motor_kw_indust = 5.0
        self.motor_eff = 0.8
        self.tool_profiles = [
            {
                "name": "Gen HSS",
                "type": C.CUT_HSS,
                "rad_m": 0.4,
                "rad_i": 0.4 / 25.4,
            },
            {
                "name": "Gen CARB",
                "type": C.CUT_CARB,
                "rad_m": 0.8,
                "rad_i": 0.8 / 25.4,
            },
        ]
        self.active_tool_idx = 0
        self.tp_D = 20.0
        self.tp_d = 15.0
        self.tp_L = 50.0
        self.tp_angle = 0.0
        self.th_type = C.TH_METRIC
        self.th_diam = 12.0
        self.th_pitch = 1.75
        self.th_minor = 0.0
        self.th_infeed = 0.0
        self.cv_unit = C.UNIT_METRIC
        self.cv_val = 10.0
        self.cv_mm = 0.0
        self.cv_inch = 0.0
        self.cv_frac = ""
        self.wr_type = C.TH_METRIC
        self.wr_diam = 12.0
        self.wr_pitch = 1.75
        self.wr_wire = 1.0
        self.wr_result = 0.0
        self.wr_best = 0.0
        self.wt_matl = C.WORK_MILD
        self.wt_diam = 25.4
        self.wt_len = 100.0
        self.wt_result = 0.0
        self.sp_diam = 25.4
        self.sp_vc = 30.0
        self.sp_rpm = 0.0
        self.gr_pitch_cut = 1.75
        self.gr_pitch_ls = 2.0
        self.gr_gears = "20,24,30,32,36,40,44,48,50,52,56,60,64,80,100,120,127"
        self.gr_results = []
        self.bc_diam = 50.0
        self.bc_holes = 6
        self.bc_results = []
        self.tr_mode = 0
        self.tr_v1 = 10.0
        self.tr_v2 = 10.0
        self.tr_A = 0.0
        self.tr_B = 0.0
        self.tr_C = 0.0
        self.tr_ang_a = 0.0
        self.tr_ang_b = 0.0
        self.ar_radius = 50.0
        self.ar_angle = 90.0
        self.ar_arc_len = 0.0
        self.ar_chord = 0.0
        self.dp_diam = 10.0
        self.dp_angle = 118.0
        self.dp_result = 0.0
        self.td_diam = 6.0
        self.td_pitch = 1.0
        self.td_result = 5.0
        self.ui_left = []
        self.ui_right = []
        self.ui_rpm = ""
        self.ui_feed_m = ""
        self.ui_pwr = ""
        self.ui_time = ""
        self.ui_ra = ""
        self.ui_max_doc = ""
        self.ui_rpm_warn = ""
        self.ui_res = ""
        self.ui_rows = []
        self.bc_rows = []

        self.is_typing = False
        self.kb_force = False
        self.text_lines = []
        self.scroll_pos = 0


state = None
