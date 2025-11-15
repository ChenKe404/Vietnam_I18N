
#define ERR_FILE_NOT_FOUND(name) error("File \"" #name "\" cannot be found in \"loc.zip\"!");

#define CHECK_FILE(name) \
if (!g_zip_loc.exists(#name)) { \
    ERR_FILE_NOT_FOUND(name); \
    g_text.clear(); \
    return false; \
}

// 初始化资源, 检查必须的资源文件是否存在
bool init_resource() {
    auto path = g_loc_dir + "loc.zip";
    g_zip_loc = ck::zip_open(path.c_str());
    if (!g_zip_loc.is_open()) {
        error_tr("File cannot be found: " + path);
        return false;
    }

    auto dat = g_zip_loc.read("text.ckt");
    if (!dat) {
        ERR_FILE_NOT_FOUND(text.ckt);
        return false;
    }
    g_text.load(dat.get(), dat.size());

    CHECK_FILE(font_s_lo.ckf)
    CHECK_FILE(font_s.ckf)
    CHECK_FILE(font_m.ckf)
    CHECK_FILE(font_l.ckf)
    CHECK_FILE(font_l_hi.ckf)
    CHECK_FILE(font_l_hi.ckf)

    return true;
}