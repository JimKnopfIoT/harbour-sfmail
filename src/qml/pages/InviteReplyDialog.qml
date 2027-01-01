import QtQuick 2.6
import Sailfish.Silica 1.0
import Nemo.Email 0.1
import SFMail.Gpg 1.0

// Confirms the answer to a calendar invitation. An answer is a mail to an
// address the invitation names, so that address is shown before anything goes
// out, and so is the address it is sent as: the organizer's calendar can only
// match the answer when it comes from the address that was invited.
Dialog {
    id: dialog
    allowedOrientations: defaultAllowedOrientations

    property var invite: ({})
    property string partstat: "ACCEPTED"
    property string fromAddress: ""        // sender of the mail the invitation came in
    property int accountId: 0              // account that mail belongs to
    property bool discreet: false          // the invitation came encrypted

    // The choice, read by the caller once accepted.
    readonly property var _picked: identityCombo.currentIndex >= 0 && identityCombo.currentIndex < identities.count
                                   ? identities.get(identityCombo.currentIndex) : null
    readonly property int replyAccountId: _picked ? _picked.accountId : 0
    readonly property string attendee: _picked ? _picked.address : ""
    readonly property string fromAlias: _picked ? _picked.alias : ""
    readonly property bool openCalendar: dialog.partstat !== "DECLINED" && calendarSwitch.checked

    property int _rev: 0
    readonly property bool _invited: (dialog._rev, dialog._isInvited(dialog.attendee))
    canAccept: dialog._picked !== null && ("" + invite.organizer) !== ""

    function _isInvited(address) {
        var list = dialog.invite.attendees ? dialog.invite.attendees : []
        for (var i = 0; i < list.length; ++i)
            if (list[i].address === ("" + address).toLowerCase()) return true
        return false
    }

    EmailAccountListModel { id: accountsModel }
    ListModel { id: identities }           // {accountId, address, alias}
    Connections {
        target: accountsModel
        onModelReset: dialog._build()
        onAccountsAdded: dialog._build()
        onAccountsRemoved: dialog._build()
        onAccountsUpdated: dialog._build()
    }
    Component.onCompleted: _build()

    // Every address of the user, the invited one preselected: first within the
    // account the mail arrived in, then in any other, else that account's own.
    function _build() {
        identities.clear()
        var sameAccount = -1, invitedHere = -1, invitedElsewhere = -1
        function add(id, address, alias) {
            var n = identities.count
            identities.append({ "accountId": id, "address": address, "alias": alias })
            if (id === dialog.accountId && sameAccount < 0) sameAccount = n
            if (!dialog._isInvited(address)) return
            if (id === dialog.accountId) { if (invitedHere < 0) invitedHere = n }
            else if (invitedElsewhere < 0) invitedElsewhere = n
        }
        for (var i = 0; i < accountsModel.numberOfAccounts; ++i) {
            var addr = "" + accountsModel.emailAddress(i)
            var id = accountsModel.accountId(i)
            add(id, addr, "")
            var aliases = Gpg.accountAliases(addr)
            for (var j = 0; j < aliases.length; ++j) add(id, "" + aliases[j], "" + aliases[j])
        }
        identityCombo.currentIndex = invitedHere >= 0 ? invitedHere
                                   : invitedElsewhere >= 0 ? invitedElsewhere
                                   : sameAccount >= 0 ? sameAccount : 0
        dialog._rev++
    }

    SilicaFlickable {
        anchors.fill: parent
        contentHeight: col.height + Theme.paddingLarge

        Column {
            id: col
            width: parent.width
            spacing: Theme.paddingMedium

            DialogHeader {
                acceptText: qsTr("Send answer")
                cancelText: qsTr("Cancel")
                title: dialog.partstat === "ACCEPTED" ? qsTr("Accept the invitation?")
                     : dialog.partstat === "TENTATIVE" ? qsTr("Accept tentatively?")
                     : qsTr("Decline the invitation?")
            }
            Label {
                x: Theme.horizontalPageMargin
                width: parent.width - 2 * Theme.horizontalPageMargin
                visible: text !== ""
                wrapMode: Text.Wrap
                textFormat: Text.PlainText
                color: Theme.highlightColor
                text: dialog.invite.summary ? "" + dialog.invite.summary : ""
            }
            Label {
                x: Theme.horizontalPageMargin
                width: parent.width - 2 * Theme.horizontalPageMargin
                wrapMode: Text.Wrap
                textFormat: Text.PlainText
                font.pixelSize: Theme.fontSizeSmall
                text: qsTr("The answer goes to %1.").arg("" + dialog.invite.organizer)
            }
            // Meeting services send for their users, so this is a hint, not an alarm.
            Label {
                visible: ("" + dialog.invite.organizer).toLowerCase() !== dialog.fromAddress.toLowerCase()
                x: Theme.horizontalPageMargin
                width: parent.width - 2 * Theme.horizontalPageMargin
                wrapMode: Text.Wrap
                textFormat: Text.PlainText
                font.pixelSize: Theme.fontSizeSmall
                color: "#ffa726"
                text: qsTr("The invitation itself was sent by a different address: %1").arg(dialog.fromAddress)
            }
            ComboBox {
                id: identityCombo
                width: parent.width
                label: qsTr("Answer as")
                menu: ContextMenu {
                    Repeater {
                        model: identities
                        MenuItem { text: model.address }
                    }
                }
            }
            Label {
                visible: dialog._picked !== null && !dialog._invited
                x: Theme.horizontalPageMargin
                width: parent.width - 2 * Theme.horizontalPageMargin
                wrapMode: Text.Wrap
                font.pixelSize: Theme.fontSizeSmall
                color: "#ffa726"
                text: qsTr("This address is not on the list of invited people. The organizer's calendar may not be able to match the answer.")
            }
            Label {
                visible: dialog.discreet
                x: Theme.horizontalPageMargin
                width: parent.width - 2 * Theme.horizontalPageMargin
                wrapMode: Text.Wrap
                font.pixelSize: Theme.fontSizeSmall
                color: "#ffa726"
                text: qsTr("The invitation was encrypted, the answer is not. It leaves out title, place and time, but anyone on the way can see that you are answering an invitation and how.")
                      + (dialog.invite.occurrence === true
                         ? " " + qsTr("Since this is a single date of a repeating event, the answer has to name that date.") : "")
            }
            TextSwitch {
                id: calendarSwitch
                visible: dialog.partstat !== "DECLINED"
                checked: true
                text: qsTr("Then open the event in the calendar")
                description: qsTr("Answering does not enter it there; you confirm the import in the calendar app.")
            }
        }
        VerticalScrollDecorator { }
    }
}
