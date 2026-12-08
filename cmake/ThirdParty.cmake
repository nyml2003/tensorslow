# 第三方依赖只剩 ANTLR（手写 parser 落地后连它一起删）。
# gsl 与 nlohmann/json 已移除：
#   - gsl 只用于 KlassPtr = gsl::owner<Klass*>，本质是非拥有裸指针，直接用 Klass*
#   - nlohmann/json 在仓库里 0 处使用
include(cmake/Antlr.cmake)
