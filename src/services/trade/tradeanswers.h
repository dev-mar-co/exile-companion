#pragma once

#include "core/common/result.h"
#include "services/net/httpclient.h"
#include "services/trade/listing.h"

#include <QJsonObject>

/// Reads what the trade site sends. Anything unexpected is an error or left out,
/// never filled with a guess.
namespace ec::tradeanswers {

/// The answer as JSON, or why there is none:
/// `network.timeout`, `network.failed`, `trade.rateLimited`, `trade.blocked` (a
/// check for humans), `trade.unavailable`, `trade.tooComplex`, `trade.refused`
/// with the words of the site, or `trade.badAnswer`.
[[nodiscard]] Result<QJsonObject> read(const HttpResponse &response);

[[nodiscard]] Result<QList<League>> leagues(const QJsonObject &answer);
[[nodiscard]] Result<SearchResult> search(const QJsonObject &answer);
[[nodiscard]] Result<QList<Listing>> listings(const QJsonObject &answer);
[[nodiscard]] Result<ExchangeResult> exchange(const QJsonObject &answer);

} // namespace ec::tradeanswers
