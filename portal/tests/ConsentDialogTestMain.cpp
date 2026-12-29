// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
#include <QtQuickTest/quicktest.h>

class Setup : public QObject {
    Q_OBJECT
public Q_SLOTS:
    void applicationAvailable() {
        qputenv("QT_QUICK_CONTROLS_STYLE", "Basic");
    }
};

QUICK_TEST_MAIN_WITH_SETUP(PanePortalConsentDialog, Setup)
#include "ConsentDialogTestMain.moc"
