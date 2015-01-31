// This file is part of Noteahead.
// Copyright (C) 2026 Jussi Lind <jussi.lind@iki.fi>
//
// Noteahead is free software: you can redistribute it and/or modify
// it under the terms of the GNU General Public License as published by
// the Free Software Foundation, either version 3 of the License, or
// (at your option) any later version.
// Noteahead is distributed in the hope that it will be useful,
// but WITHOUT ANY WARRANTY; without even the implied warranty of
// MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the
// GNU General Public License for more details.
//
// You should have received a copy of the GNU General Public License
// along with Noteahead. If not, see <http://www.gnu.org/licenses/>.

#ifndef KICK_SYNTH_FM_OPERATOR_CONTROLLER_HPP
#define KICK_SYNTH_FM_OPERATOR_CONTROLLER_HPP

#include <QObject>
#include <QString>
#include <QVariantList>

#include <cstddef>

namespace noteahead {

class KickSynthFmDialogModel;

//! One operator of KickSynthFmDialogModel, as QML sees it.
class KickSynthFmOperatorController : public QObject
{
    Q_OBJECT

    Q_PROPERTY(int index READ index CONSTANT)
    Q_PROPERTY(QString title READ title CONSTANT)

    Q_PROPERTY(bool enabled READ enabled WRITE setEnabled NOTIFY changed)
    Q_PROPERTY(int waveform READ waveform WRITE setWaveform NOTIFY changed)
    Q_PROPERTY(int ratio READ ratio WRITE setRatio NOTIFY changed)
    Q_PROPERTY(int level READ level WRITE setLevel NOTIFY changed)
    Q_PROPERTY(int attack READ attack WRITE setAttack NOTIFY changed)
    Q_PROPERTY(int decay READ decay WRITE setDecay NOTIFY changed)
    Q_PROPERTY(int curve READ curve WRITE setCurve NOTIFY changed)

    Q_PROPERTY(bool carrier READ carrier NOTIFY changed)
    Q_PROPERTY(QVariantList modulatedBy READ modulatedBy NOTIFY changed)
    Q_PROPERTY(bool feedbackOperator READ feedbackOperator CONSTANT)

public:
    KickSynthFmOperatorController(size_t index, KickSynthFmDialogModel & owner);

    int index() const;
    QString title() const;

    bool enabled() const;
    void setEnabled(bool enabled);
    int waveform() const;
    void setWaveform(int waveform);
    int ratio() const;
    void setRatio(int ratio);
    int level() const;
    void setLevel(int level);
    int attack() const;
    void setAttack(int attack);
    int decay() const;
    void setDecay(int decay);
    int curve() const;
    void setCurve(int curve);

    bool carrier() const;
    QVariantList modulatedBy() const;
    bool feedbackOperator() const;

signals:
    void changed();

private:
    size_t m_index;
    KickSynthFmDialogModel & m_owner;
};

} // namespace noteahead

#endif // KICK_SYNTH_FM_OPERATOR_CONTROLLER_HPP
