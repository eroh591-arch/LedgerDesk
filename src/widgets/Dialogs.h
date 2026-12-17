#pragma once

#include <QString>
#include <QWidget>

#include "Model.h"

class QWidget;

namespace Dialogs {

bool transaction(QWidget *parent, const Transaction *edit = nullptr,
                 TxType preset = TxType::Expense);
bool account(QWidget *parent, const Account *edit = nullptr);
bool category(QWidget *parent, const Category *edit = nullptr,
              TxType preset = TxType::Expense);
bool tag(QWidget *parent, const Tag *edit = nullptr);
bool templateEdit(QWidget *parent, const Template *edit = nullptr);
bool scheduled(QWidget *parent, const Scheduled *edit = nullptr);
bool budget(QWidget *parent, const Budget *edit = nullptr);   // v2.0 预算
bool goal(QWidget *parent, const SavingsGoal *edit = nullptr);   // v3.0 储蓄目标
// 存入 / 取出金额输入框：返回 USD 基准金额，0 表示取消。
double goalAmount(QWidget *parent, const QString &title, const QString &subtitle,
                  double maxDisplay, double suggestedDisplay = 0.0);
bool rate(QWidget *parent, const QString &code);
bool confirm(QWidget *parent, const QString &title, const QString &text,
             const QString &acceptText = QStringLiteral("删除"), bool danger = true);

} // namespace Dialogs
