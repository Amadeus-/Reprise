/*
 * SPDX-License-Identifier: GPL-3.0-only
 * MuseScore-Studio-CLA-applies
 *
 * MuseScore Studio
 * Music Composition & Notation
 *
 * Copyright (C) 2026 MuseScore Limited and others
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License version 3 as
 * published by the Free Software Foundation.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program.  If not, see <https://www.gnu.org/licenses/>.
 */

#pragma once

#include <cstdint>
#include <string>

#include <QObject>
#include <QString>
#include <QTimer>

#include "modularity/ioc.h"
#include "global/iglobalconfiguration.h"

#include "ifeedbackqueueservice.h"
#include "ifeedbacksubmitservice.h"

namespace mu::reprise {
//! NOTE: The single owner of IFeedbackQueueService (Reprise 0.20.1 Feedback Client, Phase 2 offline queue). Persists a
//! failed-while-offline submission as ONE folder per submission under <userAppDataPath>/feedback_queue -- payload.json plus
//! copies of the chosen attachments and the captured recent-log tail -- and drains the queue by re-POSTing each through the
//! globally-exported IFeedbackSubmitService. A QObject so it can own a backoff QTimer (single-shot, re-armed by onRetryTick):
//! the timer runs ONLY while items remain queued (first retry ~30s after enqueue, backing off to a few minutes), and stops --
//! so there is NO background network -- once the queue is empty. No live connectivity listener; retry is launch (kickRetry)
//! + after a successful foreground submit (the dialog calls drain) + this backoff poll. App-lifetime (registerExports).
class FeedbackQueueService : public QObject, public IFeedbackQueueService
{
    Q_OBJECT

    muse::GlobalInject<muse::IGlobalConfiguration> globalConfiguration;
    muse::GlobalInject<IFeedbackSubmitService> feedbackSubmitService;

public:
    explicit FeedbackQueueService(QObject* parent = nullptr);
    ~FeedbackQueueService() override;

    std::string enqueue(const FeedbackSubmission& submission) override;
    int drain() override;
    int pendingCount() const override;
    std::string queueDir() const override;
    std::string describeQueue() const override;
    void kickRetry() override;

private:
    //! The absolute queue directory (<userAppDataPath>/feedback_queue). Created on demand.
    QString queueDirPath() const;

    //! Start the single-shot retry timer after `ms` (used by enqueue / kickRetry / the re-arm in onRetryTick).
    void scheduleNext(int32_t ms);

    //! Timer slot: drain once; if anything remains, re-arm at the current backoff and advance it; else reset the backoff.
    void onRetryTick();

    QTimer m_timer;

    //! The next backoff interval to use, in ms. Reset to the floor whenever the queue empties / a fresh enqueue starts the
    //! loop; doubled (capped) on each failed retry.
    int32_t m_backoffMs = 30000;
};
}
