#include "qq_music.h"

#include "http_client.h"

#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QRegularExpression>

namespace tool::utils {
namespace {
// 构造 UniformRuleCtrl 请求的 body。
// songmid 以 "00" 开头时走 mids 字段，否则当作数字 songid 走 ids 字段。
QByteArray buildTrackInfoRequest(const QString& idOrMid) {
    QJsonObject commObj;
    commObj["ct"] = "26";
    commObj["cv"] = "2010101";
    commObj["v"] = "2010101";

    QJsonObject paramObj;
    paramObj["types"] = QJsonArray{1};
    paramObj["ctx"] = 0;
    if (idOrMid.startsWith(QStringLiteral("00"))) {
        paramObj["mids"] = QJsonArray{idOrMid};
    } else {
        paramObj["ids"] = QJsonArray{idOrMid.toLongLong()};
    }

    QJsonObject reqObj;
    reqObj["module"] = "music.trackInfo.UniformRuleCtrl";
    reqObj["method"] = "CgiGetTrackInfo";
    reqObj["param"] = paramObj;

    QJsonObject rootObj;
    rootObj["comm"] = commObj;
    rootObj["req"] = reqObj;

    return QJsonDocument(rootObj).toJson();
}

// 请求一次接口，返回 tracks[0] 这个 JSON 对象（歌曲本身）。失败时返回空对象。
//
// 重要：tracks[0] 里还嵌着 "singer":[{...}] 与 "album":{...}，它们各自也带 id/mid：
//   track : "id":726562018,  "mid":"004cywEu01htFe", "name":"晨昏线"
//   singer: "id":192216,     "mid":"001HBhty3s7aog", "name":"美依礼芽MARiA"
//   album : "id":102724667,  "mid":"000b6qAC3b22r2", "name":"五光十色"
// 所以取值一律用顶层 .value()，绝不能递归遍历整棵 JSON 找 mid。
QJsonObject requestTrackObject(const QString& idOrMid) {
    if (idOrMid.isEmpty()) {
        return {};
    }

    const auto response = httpPost(QUrl(QStringLiteral("https://u.y.qq.com/cgi-bin/musicu.fcg")),
                                   buildTrackInfoRequest(idOrMid),
                                   QStringLiteral("application/json"),
                                   10000);

    if (not response.success or response.content.isEmpty()) {
        return {};
    }

    // 该接口偶尔返回 `: undefined`，不是合法 JSON，先替换成 null
    static const QRegularExpression kUndefined(QStringLiteral(R"((:\s*)undefined\b)"));
    const auto content = QString(response.content).replace(kUndefined, QStringLiteral("\\1null"));

    const auto json = QJsonDocument::fromJson(content.toUtf8());
    if (not json.isObject()) {
        return {};
    }

    const auto reqValue = json.object().value(QStringLiteral("req"));
    if (not reqValue.isObject()) {
        return {};
    }

    const auto dataValue = reqValue.toObject().value(QStringLiteral("data"));
    if (not dataValue.isObject()) {
        return {};
    }

    const auto tracksValue = dataValue.toObject().value(QStringLiteral("tracks"));
    if (not tracksValue.isArray() or tracksValue.toArray().isEmpty()) {
        return {};
    }

    return tracksValue.toArray().first().toObject();
}
} // namespace

QqSongIds querySongInfo(const QString& idOrMid) {
    QqSongIds ids;

    const auto track = requestTrackObject(idOrMid);
    if (track.isEmpty()) {
        return ids;
    }

    ids.songMid = track.value(QStringLiteral("mid")).toString();
    ids.title = track.value(QStringLiteral("name")).toString();

    const auto numericId = track.value(QStringLiteral("id")).toInteger(-1);
    if (numericId > 0) {
        ids.songId = QString::number(numericId);
    }

    return ids;
}

QStringList queryOtherQids(const QString& idOrMid) {
    QStringList result;

    const auto track = requestTrackObject(idOrMid);
    if (track.isEmpty()) {
        return result;
    }

    const auto mid = track.value(QStringLiteral("mid")).toString();
    if (not mid.isEmpty() and mid != idOrMid) {
        result.push_back(mid);
    }

    const auto numericId = track.value(QStringLiteral("id")).toInteger(-1);
    const auto id = QString::number(numericId);
    if (numericId > 0 and id != idOrMid) {
        result.push_back(id);
    }

    return result;
}

QqSongIds resolveShareLink(const QString& shareUrl) {
    QqSongIds ids;

    // 第 1 步：跟随重定向，从最终地址里取 songid。
    // 实测 https://c6.y.qq.com/base/fcgi-bin/u?__=xxxx 会 302 到
    //   https://y.qq.com/n/ryqq_v2/songDetail/726562018?ADTAG=...
    const auto response = httpGet(QUrl(shareUrl), 15000);
    if (not response.success) {
        return ids;
    }

    static const QRegularExpression kSongDetail(QStringLiteral(R"(/songDetail/(\d+))"));
    if (const auto match = kSongDetail.match(response.finalUrl.toString()); match.hasMatch()) {
        ids.songId = match.captured(1);
    }

    // 第 2 步：songmid 与歌名走官方接口，不解析 HTML。
    // 落地页结构里 songid 后面紧跟的是 singer 数组，正则容易抓到歌手的 mid。
    if (not ids.songId.isEmpty()) {
        const auto info = querySongInfo(ids.songId);
        ids.songMid = info.songMid;
        if (ids.title.isEmpty()) {
            ids.title = info.title;
        }
    }

    return ids;
}
} // namespace tool::utils
