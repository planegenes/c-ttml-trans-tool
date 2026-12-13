#ifndef FTTMLTOOL_UTILS_QQ_MUSIC_H
#define FTTMLTOOL_UTILS_QQ_MUSIC_H

#include <QString>
#include <QStringList>

namespace tool::utils {
// QQ 音乐一首歌的三种标识
struct QqSongIds {
    QString songId;  // 纯数字，来自落地页 URL 的 /songDetail/<id>
    QString songMid; // 00 开头的字母数字串
    QString title;   // 歌名（可能为空）

    [[nodiscard]] bool isValid() const { return not songId.isEmpty() or not songMid.isEmpty(); }
};

// 通过 QQ 音乐官方接口（music.trackInfo.UniformRuleCtrl）按 songid 或 songmid 查询歌曲信息。
//
// 返回的 tracks[0] 顶层才有歌曲本身的 id / mid / name；里面还嵌着 singer 数组与 album
// 对象，它们各自也带 id 与 mid，所以只能取顶层字段，不能遍历。
[[nodiscard]] QqSongIds querySongInfo(const QString& idOrMid);

// 按 songid 或 songmid 查询同一首歌的另一种 ID。返回空列表表示查询失败或无互补 ID。
[[nodiscard]] QStringList queryOtherQids(const QString& idOrMid);

// 解析 QQ 音乐分享短链（形如 https://c6.y.qq.com/base/fcgi-bin/u?__=xxxx）。
//
// 实现分两步：
//   1. songid —— GET 短链，从 302 后的最终地址里抓 /songDetail/<songid>，这一步非常可靠
//   2. songmid / 歌名 —— 用官方接口按 songid 查，不用解析落地页 HTML
//
// 之所以不解析 HTML：实测落地页 window.__INITIAL_DATA__ 里
//   "id":726562018,"ctime":"…","singer":[{"id":192216,"mid":"001HBhty3s7aog",…}]
// songid 之后先遇到的是 singer 数组，用「从 id 向后找 mid」的正则会抓到歌手的 mid。
[[nodiscard]] QqSongIds resolveShareLink(const QString& shareUrl);
} // namespace tool::utils

#endif // FTTMLTOOL_UTILS_QQ_MUSIC_H
