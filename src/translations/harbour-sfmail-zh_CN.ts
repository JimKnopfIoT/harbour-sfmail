<?xml version="1.0" encoding="utf-8"?>
<!DOCTYPE TS>
<TS version="2.1" language="zh_CN">
<context>
    <name>InviteReplyDialog</name>
    <message>
        <source>Send answer</source>
        <translation>发送答复</translation>
    </message>
    <message>
        <source>Cancel</source>
        <translation>取消</translation>
    </message>
    <message>
        <source>Accept the invitation?</source>
        <translation>接受邀请？</translation>
    </message>
    <message>
        <source>Accept tentatively?</source>
        <translation>暂时接受？</translation>
    </message>
    <message>
        <source>Decline the invitation?</source>
        <translation>拒绝邀请？</translation>
    </message>
    <message>
        <source>The answer goes to %1.</source>
        <translation>答复将发送至 %1。</translation>
    </message>
    <message>
        <source>The invitation itself was sent by a different address: %1</source>
        <translation>邀请本身由另一个地址发出：%1</translation>
    </message>
    <message>
        <source>Answer as</source>
        <translation>答复身份</translation>
    </message>
    <message>
        <source>This address is not on the list of invited people. The organizer&apos;s calendar may not be able to match the answer.</source>
        <translation>此地址不在受邀者名单中。组织者的日历可能无法匹配该答复。</translation>
    </message>
    <message>
        <source>The invitation was encrypted, the answer is not. It leaves out title, place and time, but anyone on the way can see that you are answering an invitation and how.</source>
        <translation>邀请已加密，但答复未加密。答复不含标题、地点和时间，但传输途中仍可看出您在答复邀请以及答复内容。</translation>
    </message>
    <message>
        <source>Then open the event in the calendar</source>
        <translation>然后在日历中打开该活动</translation>
    </message>
    <message>
        <source>Answering does not enter it there; you confirm the import in the calendar app.</source>
        <translation>答复不会将其加入日历；请在日历应用中确认导入。</translation>
    </message>
    <message>
        <source>Since this is a single date of a repeating event, the answer has to name that date.</source>
        <translation>由于这是重复活动中的单个日期，答复中必须注明该日期。</translation>
    </message>
</context>
<context>
    <name>AboutPage</name>
    <message>
        <source>About SF-Mail</source>
        <translation>关于 SF-Mail</translation>
    </message>
    <message>
        <source>SF-Mail</source>
        <translation>SF-Mail</translation>
    </message>
    <message>
        <source>Secure Friendly Mail</source>
        <translation>Secure Friendly Mail</translation>
    </message>
    <message>
        <source>Version %1</source>
        <translation>版本 %1</translation>
    </message>
    <message>
        <source>Making e-mail encryption easy and friendly on Sailfish OS. Reads, writes, encrypts, decrypts and signs mail with built-in OpenPGP (PGP/MIME and inline) — and, when enabled, S/MIME (PKI / X.509) — using a bundled modern GnuPG with its own keyring.</source>
        <translation>让 Sailfish OS 上的邮件加密变得简单而友好。使用内置的 OpenPGP（PGP/MIME 与内联）读取、撰写、加密、解密和签名邮件；启用后还支持 S/MIME（PKI / X.509）。底层是随应用附带的新版 GnuPG，并使用自己的密钥环。</translation>
    </message>
    <message>
        <source>Features</source>
        <translation>功能</translation>
    </message>
    <message>
        <source>Enable S/MIME (PKI / X.509)</source>
        <translation>启用 S/MIME（PKI / X.509）</translation>
    </message>
    <message>
        <source>Adds certificate management and S/MIME decrypt / import in the mail view. Off keeps the app PGP-only and slim.</source>
        <translation>在邮件视图中加入证书管理以及 S/MIME 解密／导入。关闭时应用仅支持 PGP，更为精简。</translation>
    </message>
    <message>
        <source>OpenPGP backend</source>
        <translation>OpenPGP 后端</translation>
    </message>
    <message>
        <source>ready</source>
        <translation>就绪</translation>
    </message>
    <message>
        <source>unavailable</source>
        <translation>不可用</translation>
    </message>
    <message>
        <source>Keyring</source>
        <translation>密钥环</translation>
    </message>
    <message>
        <source>Diagnostics</source>
        <translation>诊断</translation>
    </message>
    <message>
        <source>Debug logging</source>
        <translation>调试日志</translation>
    </message>
    <message>
        <source>System</source>
        <translation>系统</translation>
    </message>
    <message>
        <source>Open mail notifications in this app</source>
        <translation>在本应用中打开邮件通知</translation>
    </message>
    <message>
        <source>Switched on, but the other mail client is holding the connection right now — this takes effect once it is closed.</source>
        <translation>已开启，但另一个邮件客户端此刻仍占用着该连接——关闭它之后即可生效。</translation>
    </message>
    <message>
        <source>Takes over mail notifications, mailto: links and &quot;share via email&quot;. Off means the client you used before keeps them.</source>
        <translation>接管邮件通知、mailto: 链接和“通过邮件分享”。关闭则由你此前使用的客户端继续处理。</translation>
    </message>
    <message>
        <source>Write a debug.log in the app&apos;s data folder to help diagnose a problem. It records what the app does, including the address you send from and the names of attachments — switch it on while reproducing a fault, then off again. Mail and keys are never written to it.</source>
        <translation>在应用的数据目录中写入 debug.log，以便排查问题。它会记录应用的操作，包括你的发件地址和附件名称——请在重现故障时开启，之后再关闭。邮件内容和密钥绝不会写入其中。</translation>
    </message>
    <message>
        <source>You may see the other mail client&apos;s tile flash up when you tap a notification. Nothing is starting there: the home screen draws a placeholder for whoever claims the mail service, the message itself opens here, and the empty placeholder disappears again. It does not affect this app.

If it bothers you, take the other entry out of that lookup from a root shell. This is cosmetic, changes nothing about how mail works, and a system update restores the file anyway:</source>
        <translation>轻触通知时，另一个邮件程序的磁贴可能会闪现一下。那里并没有启动任何东西：主屏幕为声明了邮件服务的应用绘制一个占位块，邮件本身在这里打开，空占位块随后又消失。这不会影响本应用。

如果觉得碍眼，可以在 root shell 中把另一个条目从该对应关系中移出。这纯粹是外观上的改动，不会改变邮件的工作方式，系统更新也会把文件恢复回来：</translation>
    </message>
    <message>
        <source>Undo it at any time with the same command reversed:</source>
        <translation>随时可以用同一条命令反向执行来撤销：</translation>
    </message>
    <message>
        <source>While the entry is moved away, the other client has no icon in the launcher. Put it back if you want to use it again, or before switching the option above off.</source>
        <translation>条目被移走期间，另一个程序在应用列表中没有图标。若想再次使用它，或在关闭上面的选项之前，请把它放回去。</translation>
    </message>
    <message>
        <source>When mail stops arriving</source>
        <translation>收不到邮件时</translation>
    </message>
    <message>
        <source>Why accounts sometimes go quiet although the mailbox has new messages — a fault in the system&apos;s mail service, what this app was told about it, and how to get delivery back.</source>
        <translation>为什么邮箱里明明有新邮件，账户却有时毫无动静 —— 系统邮件服务中的一个故障、本应用为此得知的情况，以及如何让收信恢复正常。</translation>
    </message>
    <message>
        <source>Free software under the GNU GPL v3 or later; bundled components under their own licences (GPL, LGPL, Apache 2.0). Source code and licence texts: %1</source>
        <translation>自由软件，采用 GNU GPL v3 或更高版本授权；随附组件采用各自的许可证（GPL、LGPL、Apache 2.0）。源代码和许可证文本：%1</translation>
    </message>
</context>
<context>
    <name>AddressKnowledge</name>
    <message>
        <source>Remembered addresses</source>
        <translation>已记住的地址</translation>
    </message>
    <message>
        <source>PGP key</source>
        <translation>PGP 密钥</translation>
    </message>
    <message>
        <source>S/MIME certificate</source>
        <translation>S/MIME 证书</translation>
    </message>
    <message>
        <source>Address book</source>
        <translation>通讯录</translation>
    </message>
    <message>
        <source>Already known: %1</source>
        <translation>已知：%1</translation>
    </message>
    <message>
        <source>Looking for this address…</source>
        <translation>正在查找该地址…</translation>
    </message>
    <message>
        <source>Not known here yet</source>
        <translation>此处尚未记录</translation>
    </message>
</context>
<context>
    <name>ComposerPage</name>
    <message>
        <source>Inline PGP cannot hide blind copies — use PGP/MIME.</source>
        <translation>内联 PGP 无法隐藏密送——请使用 PGP/MIME。</translation>
    </message>
    <message>
        <source>Choose an account</source>
        <translation>选择账户</translation>
    </message>
    <message>
        <source>Enter recipients first</source>
        <translation>请先输入收件人</translation>
    </message>
    <message>
        <source>No usable signing key for %1</source>
        <translation>没有可用于 %1 的签名密钥</translation>
    </message>
    <message>
        <source>To sign the message</source>
        <translation>用于为邮件签名</translation>
    </message>
    <message>
        <source>Signing &amp; sending…</source>
        <translation>正在签名并发送…</translation>
    </message>
    <message>
        <source>Inline PGP cannot carry attachments — use PGP/MIME.</source>
        <translation>内联 PGP 无法携带附件——请使用 PGP/MIME。</translation>
    </message>
    <message>
        <source>Missing a key for one or more recipients.</source>
        <translation>缺少一个或多个收件人的密钥。</translation>
    </message>
    <message>
        <source>Inline PGP cannot encrypt attachments — use PGP/MIME.</source>
        <translation>内联 PGP 无法加密附件——请使用 PGP/MIME。</translation>
    </message>
    <message>
        <source>Encrypting &amp; sending…</source>
        <translation>正在加密并发送…</translation>
    </message>
    <message>
        <source>Send failed: %1</source>
        <translation>发送失败：%1</translation>
    </message>
    <message>
        <source>Encryption failed: %1</source>
        <translation>加密失败：%1</translation>
    </message>
    <message>
        <source>Encrypt &amp; send</source>
        <translation>加密并发送</translation>
    </message>
    <message>
        <source>Sign &amp; send</source>
        <translation>签名并发送</translation>
    </message>
    <message>
        <source>Send</source>
        <translation>发送</translation>
    </message>
    <message>
        <source>Save as draft</source>
        <translation>存为草稿</translation>
    </message>
    <message>
        <source>Could not save the draft</source>
        <translation>无法保存草稿</translation>
    </message>
    <message>
        <source>Save as template</source>
        <translation>存为模板</translation>
    </message>
    <message>
        <source>Saved as template</source>
        <translation>已存为模板</translation>
    </message>
    <message>
        <source>Could not save the template</source>
        <translation>无法保存模板</translation>
    </message>
    <message>
        <source>Add attachment</source>
        <translation>添加附件</translation>
    </message>
    <message>
        <source>New message</source>
        <translation>写邮件</translation>
    </message>
    <message>
        <source>From</source>
        <translation>发件人</translation>
    </message>
    <message>
        <source>To</source>
        <translation>收件人</translation>
    </message>
    <message>
        <source>Cc</source>
        <translation>抄送</translation>
    </message>
    <message>
        <source>Bcc</source>
        <translation>密送</translation>
    </message>
    <message>
        <source>name@example.com, …</source>
        <translation>name@example.com, …</translation>
    </message>
    <message>
        <source>＋ Add recipient</source>
        <translation>＋ 添加收件人</translation>
    </message>
    <message>
        <source>…</source>
        <translation>…</translation>
    </message>
    <message>
        <source>Subject</source>
        <translation>主题</translation>
    </message>
    <message>
        <source>Encrypt</source>
        <translation>加密</translation>
    </message>
    <message>
        <source>Sign</source>
        <translation>签名</translation>
    </message>
    <message>
        <source>Encrypted to the recipients&apos; keys and signed with your key.</source>
        <translation>用收件人的密钥加密，并用你的密钥签名。</translation>
    </message>
    <message>
        <source>Encrypted to the recipients&apos; keys.</source>
        <translation>用收件人的密钥加密。</translation>
    </message>
    <message>
        <source>Signed with your key — anyone can read it, the recipient can verify it is from you.</source>
        <translation>已用你的密钥签名——任何人都能阅读，收件人可以验证它确实来自你。</translation>
    </message>
    <message>
        <source>Format</source>
        <translation>格式</translation>
    </message>
    <message>
        <source>PGP/MIME (with attachments)</source>
        <translation>PGP/MIME（可带附件）</translation>
    </message>
    <message>
        <source>Inline PGP (text only)</source>
        <translation>内联 PGP（仅正文）</translation>
    </message>
    <message>
        <source>Message</source>
        <translation>邮件正文</translation>
    </message>
    <message>
        <source>Write your message…</source>
        <translation>写下你的邮件…</translation>
    </message>
    <message>
        <source>Attachments (%1)</source>
        <translation>附件 (%1)</translation>
    </message>
    <message>
        <source>Remove</source>
        <translation>移除</translation>
    </message>
    <message>
        <source>Select attachment</source>
        <translation>选择附件</translation>
    </message>
    <message>
        <source>No S/MIME certificate for %1 — open a signed mail from them and import it.</source>
        <translation>没有 %1 的 S/MIME 证书——请打开对方的一封签名邮件并导入证书。</translation>
    </message>
    <message>
        <source>S/MIME — sending…</source>
        <translation>S/MIME — 正在发送…</translation>
    </message>
    <message>
        <source>Encryption type</source>
        <translation>加密方式</translation>
    </message>
    <message>
        <source>OpenPGP</source>
        <translation>OpenPGP</translation>
    </message>
    <message>
        <source>S/MIME (PKI)</source>
        <translation>S/MIME（PKI）</translation>
    </message>
    <message>
        <source>🔑 PGP key + 📜 S/MIME certificate</source>
        <translation>🔑 PGP 密钥 + 📜 S/MIME 证书</translation>
    </message>
    <message>
        <source>🔑 PGP key available</source>
        <translation>🔑 有 PGP 密钥</translation>
    </message>
    <message>
        <source>📜 S/MIME certificate available</source>
        <translation>📜 有 S/MIME 证书</translation>
    </message>
    <message>
        <source>no key/certificate for this address</source>
        <translation>没有此地址的密钥／证书</translation>
    </message>
    <message>
        <source>A draft does not keep attachments. Save the draft again to store it without them.</source>
        <translation>草稿不会保留附件。请再保存一次草稿，以便在不含附件的情况下存储它。</translation>
    </message>
    <message>
        <source>The forwarded message was encrypted. Sent like this, its content goes out unencrypted. Tap Send again to send it anyway.</source>
        <translation>要转发的邮件原本是加密的。这样发送，其内容将以未加密方式发出。如仍要发送，请再次点按“发送”。</translation>
    </message>
    <message>
        <source>Sending…</source>
        <translation>正在发送…</translation>
    </message>
    <message>
        <source>This text comes from an encrypted message, but drafts and templates are stored unencrypted and may be copied to the mail server. Tap again to save it anyway.</source>
        <translation>此文本来自加密邮件，但草稿和模板会以未加密方式存储，并可能被复制到邮件服务器。再次点击仍要保存。</translation>
    </message>
    <message>
        <source>The subject was encrypted in the original message. Sent like this, it can be read by others. Change it, or tap Send again to send it anyway.</source>
        <translation>原邮件中的主题是加密的。这样发送，其他人可以读到它。请修改主题，或再次点击“发送”仍要发送。</translation>
    </message>
    <message>
        <source>The attachment “%1” cannot be read any more. Remove it or add it again.</source>
        <translation>附件“%1”已无法读取。请将其移除或重新添加。</translation>
    </message>
</context>
<context>
    <name>ConfirmDialog</name>
    <message>
        <source>Are you sure?</source>
        <translation>确定吗？</translation>
    </message>
    <message>
        <source>Delete</source>
        <translation>删除</translation>
    </message>
    <message>
        <source>Cancel</source>
        <translation>取消</translation>
    </message>
</context>
<context>
    <name>ContactPickerPage</name>
    <message>
        <source>Address book</source>
        <translation>通讯录</translation>
    </message>
    <message>
        <source>Search contacts</source>
        <translation>搜索联系人</translation>
    </message>
    <message>
        <source>No matches</source>
        <translation>无匹配项</translation>
    </message>
    <message>
        <source>No contacts with an e-mail address</source>
        <translation>没有带邮件地址的联系人</translation>
    </message>
    <message>
        <source>Forget this address</source>
        <translation>忘记此地址</translation>
    </message>
    <message>
        <source>Remembered addresses</source>
        <translation>已记住的地址</translation>
    </message>
</context>
<context>
    <name>CoverPage</name>
    <message>
        <source>OpenPGP</source>
        <translation>OpenPGP</translation>
    </message>
</context>
<context>
    <name>CryptoInfoPage</name>
    <message>
        <source>Blind copy — named in no header of this message:</source>
        <translation>密送——本邮件的任何信头中都未提及：</translation>
    </message>
    <message>
        <source>Further recipient keys above cannot be named — they are not in your keyring. Look them up on keys.openpgp.org from the menu.</source>
        <translation>上面其余的收件人密钥无法指明身份——它们不在你的密钥环中。可从菜单在 keys.openpgp.org 上查找。</translation>
    </message>
    <message>
        <source>Addressed to, but not a recipient of this copy: %1</source>
        <translation>在收件地址中列出，但不是本副本的收件人：%1</translation>
    </message>
    <message>
        <source>Listed in To/Cc</source>
        <translation>列在收件人／抄送中</translation>
    </message>
    <message>
        <source>The sender (copy to self)</source>
        <translation>发件人（发给自己的副本）</translation>
    </message>
    <message>
        <source>⚠ Blind copy — this is you</source>
        <translation>⚠ 密送——这是你</translation>
    </message>
    <message>
        <source>⚠ Blind copy — in no header</source>
        <translation>⚠ 密送——不在任何信头中</translation>
    </message>
    <message>
        <source>Cannot be named — key not in your keyring</source>
        <translation>无法指明身份——密钥不在你的密钥环中</translation>
    </message>
    <message>
        <source>A blind copy is hidden from the headers only. Every recipient key is named in the encrypted data itself, so anyone who receives this message can read this list too.</source>
        <translation>密送只是不出现在信头里。每个收件人密钥都写在加密数据本身之中，因此收到这封邮件的人同样能读到这份名单。</translation>
    </message>
    <message>
        <source>Encryption info</source>
        <translation>加密信息</translation>
    </message>
    <message>
        <source>Imported %1 key(s) into your keyring. Reopen Encryption info to refresh.</source>
        <translation>已将 %1 个密钥导入密钥环。重新打开“加密信息”即可刷新。</translation>
    </message>
    <message>
        <source>Key import failed: %1</source>
        <translation>密钥导入失败：%1</translation>
    </message>
    <message>
        <source>Searching keys.openpgp.org…</source>
        <translation>正在搜索 keys.openpgp.org…</translation>
    </message>
    <message>
        <source>keys.openpgp.org has the sender&apos;s key:
%1%2
The key this message used (0x%3) belongs to it (encryption subkey). Verify the fingerprint, then import.</source>
        <translation>keys.openpgp.org 上有发件人的密钥：
%1%2
本邮件所用的密钥 (0x%3) 属于它（加密子密钥）。请先核对指纹，再导入。</translation>
    </message>
    <message>
        <source>⚠ SECURITY: the message used key 0x%1, but a DIFFERENT key is published for this address:
%2%3
This can mean an old/wrong/forged key. Only import if you trust this.</source>
        <translation>⚠ 安全提示：本邮件用的是密钥 0x%1，但该地址公布的却是另一个密钥：
%2%3
这可能是旧的、错误的或伪造的密钥。只有在你确信可信时才导入。</translation>
    </message>
    <message>
        <source>Import key from message</source>
        <translation>从邮件导入密钥</translation>
    </message>
    <message>
        <source>Search key on keys.openpgp.org</source>
        <translation>在 keys.openpgp.org 上搜索密钥</translation>
    </message>
    <message>
        <source>Copy to clipboard</source>
        <translation>复制到剪贴板</translation>
    </message>
    <message>
        <source>Import this key</source>
        <translation>导入此密钥</translation>
    </message>
    <message>
        <source>Import anyway</source>
        <translation>仍然导入</translation>
    </message>
    <message>
        <source>Format</source>
        <translation>格式</translation>
    </message>
    <message>
        <source>Encrypted to %1 key(s)</source>
        <translation>已加密给 %1 个密钥</translation>
    </message>
    <message>
        <source>Status: </source>
        <translation>状态: </translation>
    </message>
    <message>
        <source>This key is not in your keyring.</source>
        <translation>此密钥不在你的密钥环中。</translation>
    </message>
    <message>
        <source>Created: </source>
        <translation>创建时间: </translation>
    </message>
    <message>
        <source>Fingerprint: </source>
        <translation>指纹: </translation>
    </message>
    <message>
        <source>✓ secret key present — decryptable</source>
        <translation>✓ 已有私钥——可以解密</translation>
    </message>
    <message>
        <source>No recipient key IDs found — this may not be an encrypted message.</source>
        <translation>未找到收件人密钥 ID——这可能不是一封加密邮件。</translation>
    </message>
    <message>
        <source>You hold a secret key for a recipient above — you CAN decrypt this message.</source>
        <translation>你持有上面某个收件人的私钥——你可以解密这封邮件。</translation>
    </message>
    <message>
        <source>You do NOT hold a secret key for any recipient — you cannot decrypt this. The sender probably used an old or wrong key of yours.</source>
        <translation>你没有任何一个收件人的私钥——无法解密。发件人多半用了你的旧密钥或错误的密钥。</translation>
    </message>
    <message>
        <source>The encrypted data also carries a signature; the signer is shown after decryption.</source>
        <translation>加密数据中还带有签名；签名者会在解密后显示。</translation>
    </message>
</context>
<context>
    <name>ExtendedSearchPage</name>
    <message>
        <source>Sender</source>
        <translation>发件人</translation>
    </message>
    <message>
        <source>Recipient</source>
        <translation>收件人</translation>
    </message>
    <message>
        <source>Subject</source>
        <translation>主题</translation>
    </message>
    <message>
        <source>Text</source>
        <translation>正文</translation>
    </message>
    <message>
        <source>The text cannot be negated — the mail framework only searches for text that is contained.</source>
        <translation>正文条件无法取反——邮件框架只能搜索包含的文本。</translation>
    </message>
    <message>
        <source>Only one text condition is possible.</source>
        <translation>只能有一个正文条件。</translation>
    </message>
    <message>
        <source>Add a condition, a date or an attachment filter.</source>
        <translation>请添加条件、日期或附件筛选。</translation>
    </message>
    <message>
        <source>The server needs at least one condition; otherwise it would hand over every message it has.</source>
        <translation>服务器至少需要一个条件，否则它会返回所有邮件。</translation>
    </message>
    <message>
        <source>Inbox</source>
        <translation>收件箱</translation>
    </message>
    <message>
        <source>Outbox</source>
        <translation>发件箱</translation>
    </message>
    <message>
        <source>Sent</source>
        <translation>已发送</translation>
    </message>
    <message>
        <source>Drafts</source>
        <translation>草稿</translation>
    </message>
    <message>
        <source>Trash</source>
        <translation>废纸篓</translation>
    </message>
    <message>
        <source>Junk</source>
        <translation>垃圾邮件</translation>
    </message>
    <message>
        <source>Encrypted</source>
        <translation>已加密</translation>
    </message>
    <message>
        <source>Search on the server</source>
        <translation>在服务器上搜索</translation>
    </message>
    <message>
        <source>Search</source>
        <translation>搜索</translation>
    </message>
    <message>
        <source>Extended search</source>
        <translation>高级搜索</translation>
    </message>
    <message>
        <source>Accounts</source>
        <translation>账户</translation>
    </message>
    <message>
        <source>No account chosen: all accounts are searched.</source>
        <translation>未选择账户：将搜索所有账户。</translation>
    </message>
    <message>
        <source>Conditions</source>
        <translation>条件</translation>
    </message>
    <message>
        <source>Match</source>
        <translation>匹配</translation>
    </message>
    <message>
        <source>all conditions</source>
        <translation>全部条件</translation>
    </message>
    <message>
        <source>any condition</source>
        <translation>任一条件</translation>
    </message>
    <message>
        <source>Field</source>
        <translation>字段</translation>
    </message>
    <message>
        <source>contains …</source>
        <translation>包含…</translation>
    </message>
    <message>
        <source>Add condition</source>
        <translation>添加条件</translation>
    </message>
    <message>
        <source>Narrow down</source>
        <translation>缩小范围</translation>
    </message>
    <message>
        <source>From date</source>
        <translation>起始日期</translation>
    </message>
    <message>
        <source>any</source>
        <translation>不限</translation>
    </message>
    <message>
        <source>To date</source>
        <translation>截止日期</translation>
    </message>
    <message>
        <source>Attachments</source>
        <translation>附件</translation>
    </message>
    <message>
        <source>either</source>
        <translation>不限</translation>
    </message>
    <message>
        <source>with attachments</source>
        <translation>有附件</translation>
    </message>
    <message>
        <source>without attachments</source>
        <translation>无附件</translation>
    </message>
    <message>
        <source>Hold a date to clear it. Attachments are only known for messages whose structure has been downloaded.</source>
        <translation>长按日期可清除。只有已下载结构的邮件才能识别附件。</translation>
    </message>
    <message>
        <source>No connection — the server cannot be searched right now.</source>
        <translation>没有网络连接 — 目前无法搜索服务器。</translation>
    </message>
    <message numerus="yes">
        <source>%n match(es)</source>
        <translation>
            <numerusform>%n 个结果</numerusform>
        </translation>
    </message>
    <message>
        <source>(no subject)</source>
        <translation>（无主题）</translation>
    </message>
    <message>
        <source>Searching…</source>
        <translation>正在搜索…</translation>
    </message>
    <message>
        <source>Searching on the server…</source>
        <translation>正在服务器上搜索…</translation>
    </message>
    <message>
        <source>The server search did not finish. Not every account type can search on the server.</source>
        <translation>服务器搜索未完成。并非所有账户类型都支持在服务器上搜索。</translation>
    </message>
    <message>
        <source>Only the newest matches are shown — narrow the search to see the rest.</source>
        <translation>仅显示最新的结果——缩小搜索范围以查看其余结果。</translation>
    </message>
    <message numerus="yes">
        <source>%n more match(es) on the server were not loaded.</source>
        <translation>
            <numerusform>服务器上还有 %n 个结果未加载。</numerusform>
        </translation>
    </message>
    <message numerus="yes">
        <source>%n account(s) cannot search on the server.</source>
        <translation>
            <numerusform>%n 个账户无法在服务器上搜索。</numerusform>
        </translation>
    </message>
    <message numerus="yes">
        <source>The server search failed for %n account(s).</source>
        <translation>
            <numerusform>%n 个账户的服务器搜索失败。</numerusform>
        </translation>
    </message>
    <message>
        <source>The text of encrypted messages cannot be searched; they are found by sender and subject.</source>
        <translation>无法搜索加密邮件的正文;可通过发件人和主题找到它们。</translation>
    </message>
    <message>
        <source>Does not contain</source>
        <translation>不包含</translation>
    </message>
    <message>
        <source>does not contain …</source>
        <translation>不包含…</translation>
    </message>
    <message>
        <source>The text of encrypted messages cannot be searched. They are found by sender, and by subject unless the subject is encrypted too.</source>
        <translation>无法搜索加密邮件的正文。可以按发件人查找；如果主题未加密，也可以按主题查找。</translation>
    </message>
</context>
<context>
    <name>FolderPickerPage</name>
    <message>
        <source>Inbox</source>
        <translation>收件箱</translation>
    </message>
    <message>
        <source>Outbox</source>
        <translation>发件箱</translation>
    </message>
    <message>
        <source>Sent</source>
        <translation>已发送</translation>
    </message>
    <message>
        <source>Drafts</source>
        <translation>草稿</translation>
    </message>
    <message>
        <source>Trash</source>
        <translation>废纸篓</translation>
    </message>
    <message>
        <source>Junk</source>
        <translation>垃圾邮件</translation>
    </message>
    <message>
        <source>Templates</source>
        <translation>模板</translation>
    </message>
    <message>
        <source>(unnamed)</source>
        <translation>（未命名）</translation>
    </message>
    <message>
        <source>Move to</source>
        <translation>移动到</translation>
    </message>
    <message>
        <source>%1 messages</source>
        <translation>%1 封邮件</translation>
    </message>
    <message>
        <source>No folders</source>
        <translation>没有文件夹</translation>
    </message>
    <message>
        <source>Sync the account first, then the folders show up here.</source>
        <translation>请先同步账户，文件夹随后会显示在这里。</translation>
    </message>
</context>
<context>
    <name>FoldersPage</name>
    <message>
        <source>Folders</source>
        <translation>文件夹</translation>
    </message>
    <message>
        <source>Templates</source>
        <translation>模板</translation>
    </message>
    <message>
        <source>Syncing…</source>
        <translation>正在同步…</translation>
    </message>
    <message>
        <source>Sync folders</source>
        <translation>同步文件夹</translation>
    </message>
    <message>
        <source>(unnamed)</source>
        <translation>（未命名）</translation>
    </message>
    <message>
        <source>No folders</source>
        <translation>没有文件夹</translation>
    </message>
    <message>
        <source>Pull down to sync the account</source>
        <translation>下拉以同步账户</translation>
    </message>
    <message>
        <source>Inbox</source>
        <translation>收件箱</translation>
    </message>
    <message>
        <source>Outbox</source>
        <translation>发件箱</translation>
    </message>
    <message>
        <source>Sent</source>
        <translation>已发送</translation>
    </message>
    <message>
        <source>Drafts</source>
        <translation>草稿</translation>
    </message>
    <message>
        <source>Trash</source>
        <translation>废纸篓</translation>
    </message>
    <message>
        <source>Junk</source>
        <translation>垃圾邮件</translation>
    </message>
</context>
<context>
    <name>GenerateIdentityDialog</name>
    <message>
        <source>Generate new key</source>
        <translation>生成新密钥</translation>
    </message>
    <message>
        <source>Generate</source>
        <translation>生成</translation>
    </message>
    <message>
        <source>Name</source>
        <translation>姓名</translation>
    </message>
    <message>
        <source>Your name (optional)</source>
        <translation>你的姓名（可选）</translation>
    </message>
    <message>
        <source>E-mail address</source>
        <translation>邮件地址</translation>
    </message>
    <message>
        <source>you@example.org</source>
        <translation>you@example.org</translation>
    </message>
    <message>
        <source>Passphrase</source>
        <translation>密码短语</translation>
    </message>
    <message>
        <source>At least 12 characters</source>
        <translation>至少 12 个字符</translation>
    </message>
    <message>
        <source>Repeat passphrase</source>
        <translation>重复输入密码短语</translation>
    </message>
    <message>
        <source>at least 12 characters</source>
        <translation>至少 12 个字符</translation>
    </message>
    <message>
        <source>upper- and lower-case letters</source>
        <translation>大写和小写字母</translation>
    </message>
    <message>
        <source>a digit</source>
        <translation>一个数字</translation>
    </message>
    <message>
        <source>a special character</source>
        <translation>一个特殊字符</translation>
    </message>
    <message>
        <source>passphrases match</source>
        <translation>两次输入一致</translation>
    </message>
    <message>
        <source>Command used (example data)</source>
        <translation>使用的命令（示例数据）</translation>
    </message>
</context>
<context>
    <name>HeaderPage</name>
    <message>
        <source>⚠ listed on %1 list(s)!</source>
        <translation>⚠ 已被 %1 个名单列入！</translation>
    </message>
    <message>
        <source>Done — not listed.</source>
        <translation>完成——未被列入。</translation>
    </message>
    <message>
        <source>Checking…</source>
        <translation>正在检查…</translation>
    </message>
    <message>
        <source>Check sender against blacklists</source>
        <translation>用黑名单检查发件人</translation>
    </message>
    <message>
        <source>Copy headers</source>
        <translation>复制信头</translation>
    </message>
    <message>
        <source>Header &amp; sender check</source>
        <translation>信头与发件人检查</translation>
    </message>
    <message>
        <source>Sender analysis</source>
        <translation>发件人分析</translation>
    </message>
    <message>
        <source>From</source>
        <translation>发件人</translation>
    </message>
    <message>
        <source>Return-Path</source>
        <translation>Return-Path</translation>
    </message>
    <message>
        <source>⚠ From domain (%1) ≠ Return-Path domain (%2) — possible spoofing.</source>
        <translation>⚠ From 域名 (%1) ≠ Return-Path 域名 (%2)——可能是伪造。</translation>
    </message>
    <message>
        <source>signature present (d=%1) — not cryptographically verified here</source>
        <translation>存在签名 (d=%1)——此处未做密码学验证</translation>
    </message>
    <message>
        <source>no DKIM signature</source>
        <translation>无 DKIM 签名</translation>
    </message>
    <message>
        <source>Sender IP</source>
        <translation>发件人 IP</translation>
    </message>
    <message>
        <source>Link domains (%1)</source>
        <translation>链接域名 (%1)</translation>
    </message>
    <message>
        <source>Pull down to check the sender&apos;s IP/domain — and any link domains — against blacklists. Only those values are sent to the blacklist DNS, nothing of yours.</source>
        <translation>下拉即可用黑名单检查发件人的 IP／域名以及正文中的链接域名。只有这些值会发往黑名单 DNS，不会发送任何属于你的信息。</translation>
    </message>
    <message>
        <source>Blacklists</source>
        <translation>黑名单</translation>
    </message>
    <message>
        <source>Raw headers</source>
        <translation>原始信头</translation>
    </message>
</context>
<context>
    <name>KeyDetailPage</name>
    <message>
        <source>Copy public key block</source>
        <translation>复制公钥块</translation>
    </message>
    <message>
        <source>Key details</source>
        <translation>密钥详情</translation>
    </message>
    <message>
        <source>Status: </source>
        <translation>状态: </translation>
    </message>
    <message>
        <source>secret key present</source>
        <translation>已有私钥</translation>
    </message>
    <message>
        <source>Identities (%1)</source>
        <translation>身份标识 (%1)</translation>
    </message>
    <message>
        <source>Primary key</source>
        <translation>主密钥</translation>
    </message>
    <message>
        <source>Key ID</source>
        <translation>密钥 ID</translation>
    </message>
    <message>
        <source>Fingerprint: </source>
        <translation>指纹: </translation>
    </message>
    <message>
        <source>Algorithm</source>
        <translation>算法</translation>
    </message>
    <message>
        <source>Created</source>
        <translation>创建时间</translation>
    </message>
    <message>
        <source>Expires</source>
        <translation>到期</translation>
    </message>
    <message>
        <source>Usage</source>
        <translation>用途</translation>
    </message>
    <message>
        <source>Subkeys (%1)</source>
        <translation>子密钥 (%1)</translation>
    </message>
    <message>
        <source>created </source>
        <translation>创建于 </translation>
    </message>
    <message>
        <source>expires </source>
        <translation>到期 </translation>
    </message>
    <message>
        <source>Public key block</source>
        <translation>公钥块</translation>
    </message>
    <message>
        <source>Passphrase of this key (to back it up)</source>
        <translation>此密钥的密码短语（用于备份）</translation>
    </message>
    <message>
        <source>Backup failed — wrong passphrase?</source>
        <translation>备份失败——密码短语有误？</translation>
    </message>
    <message>
        <source>Back up secret key to Documents…</source>
        <translation>将私钥备份到“文档”…</translation>
    </message>
    <message>
        <source>Save public key to Documents</source>
        <translation>将公钥保存到“文档”</translation>
    </message>
    <message>
        <source>Public key saved to %1</source>
        <translation>公钥已保存到 %1</translation>
    </message>
    <message>
        <source>Save failed</source>
        <translation>保存失败</translation>
    </message>
    <message>
        <source>It is encrypted with your passphrase, but lies outside the app sandbox. Copy it to safe off-device storage and then delete it from the phone.</source>
        <translation>它已用你的密码短语加密，但位于应用沙箱之外。请把它复制到设备之外的安全存储，然后从手机上删除。</translation>
    </message>
    <message>
        <source>Secret key backed up to %1.</source>
        <translation>私钥已备份到 %1。</translation>
    </message>
    <message>
        <source>Passphrase of this key (to extend it)</source>
        <translation>此密钥的密码短语（用于延长有效期）</translation>
    </message>
    <message>
        <source>Revocation certificate saved to %1. Keep it safe; it lets you revoke this key later even without the passphrase.</source>
        <translation>吊销证书已保存到 %1。请妥善保管；即使没有密码短语，它也能让你日后吊销此密钥。</translation>
    </message>
    <message>
        <source>No revocation certificate available for this key.</source>
        <translation>此密钥没有可用的吊销证书。</translation>
    </message>
    <message>
        <source>Really revoke this key?</source>
        <translation>确定要吊销此密钥吗？</translation>
    </message>
    <message>
        <source>This is IRREVERSIBLE. The key can never be used to encrypt to you again. Afterwards publish it so others learn it is revoked.</source>
        <translation>此操作不可撤销。今后再也无法用此密钥加密给你。吊销后请发布它，让别人知道它已被吊销。</translation>
    </message>
    <message>
        <source>Revoke</source>
        <translation>吊销</translation>
    </message>
    <message>
        <source>Publish to keys.openpgp.org</source>
        <translation>发布到 keys.openpgp.org</translation>
    </message>
    <message>
        <source>Revoke this key…</source>
        <translation>吊销此密钥…</translation>
    </message>
    <message>
        <source>Save revocation certificate…</source>
        <translation>保存吊销证书…</translation>
    </message>
    <message>
        <source>Extend validity (2 years)…</source>
        <translation>延长有效期（2 年）…</translation>
    </message>
</context>
<context>
    <name>KeyImportDialog</name>
    <message>
        <source>Re-import</source>
        <translation>重新导入</translation>
    </message>
    <message>
        <source>Import anyway</source>
        <translation>仍然导入</translation>
    </message>
    <message>
        <source>Import</source>
        <translation>导入</translation>
    </message>
    <message>
        <source>Cancel</source>
        <translation>取消</translation>
    </message>
    <message>
        <source>Import public key?</source>
        <translation>导入公钥？</translation>
    </message>
    <message>
        <source>(no user id)</source>
        <translation>（无用户 ID）</translation>
    </message>
    <message>
        <source>Key ID</source>
        <translation>密钥 ID</translation>
    </message>
    <message>
        <source>Fingerprint</source>
        <translation>指纹</translation>
    </message>
    <message>
        <source>Algorithm</source>
        <translation>算法</translation>
    </message>
    <message>
        <source>Created</source>
        <translation>创建时间</translation>
    </message>
    <message>
        <source>Expires</source>
        <translation>到期</translation>
    </message>
    <message>
        <source>never</source>
        <translation>永不</translation>
    </message>
    <message>
        <source>⚠ This key has been REVOKED by its owner. It should not be used to encrypt — import only to read old messages or to verify old signatures.</source>
        <translation>⚠ 此密钥已被其所有者吊销。不应再用它加密——仅在需要阅读旧邮件或验证旧签名时才导入。</translation>
    </message>
    <message>
        <source>This key is EXPIRED. You cannot encrypt to it until the owner extends it.</source>
        <translation>此密钥已过期。在所有者延长有效期之前，无法用它加密。</translation>
    </message>
    <message>
        <source>You already have a DIFFERENT key for %1:
0x%2  (%3)
Importing adds a SECOND key for this address — make sure this new key is genuine before you trust it.</source>
        <translation>你已经有一个属于 %1 的、不同的密钥：
0x%2  (%3)
导入会为该地址再添加第二个密钥——在信任之前，请确认这个新密钥是真的。</translation>
    </message>
    <message>
        <source>This exact key is already in your keyring. Re-importing just refreshes it (e.g. new signatures or a longer expiry).</source>
        <translation>这个密钥已经在你的密钥环中。重新导入只会刷新它（例如新的签名或更长的有效期）。</translation>
    </message>
    <message>
        <source>This key is new and valid. Verify the fingerprint with the owner through a separate channel before you rely on it.</source>
        <translation>此密钥是新的，而且有效。在依赖它之前，请通过另一条渠道与所有者核对指纹。</translation>
    </message>
    <message>
        <source>⚠ This key is NOT issued for the sender&apos;s address (%1). Its addresses are: %2. Only import it if you are sure it really is this sender&apos;s key.</source>
        <translation>⚠ 此密钥并非为发件人地址 (%1) 签发。它的地址是：%2。只有当你确信它确实是这位发件人的密钥时才导入。</translation>
    </message>
    <message>
        <source>✓ This key belongs to the sender&apos;s address (%1).</source>
        <translation>✓ 此密钥属于发件人地址 (%1)。</translation>
    </message>
    <message>
        <source>Import %1 public keys?</source>
        <translation>导入 %1 个公钥？</translation>
    </message>
    <message>
        <source>⚠ This block contains %1 further key(s), which will be imported as well:</source>
        <translation>⚠ 此密钥块还包含 %1 个其他密钥，它们也会一并导入：</translation>
    </message>
</context>
<context>
    <name>KeySelectDialog</name>
    <message>
        <source>Choose recipient keys</source>
        <translation>选择收件人密钥</translation>
    </message>
    <message>
        <source>Use selected</source>
        <translation>使用所选密钥</translation>
    </message>
    <message>
        <source>More than one key — or a revoked/expired key — was found for a recipient. Check the address and pick the right key.</source>
        <translation>某个收件人有多个密钥，或找到了已吊销／已过期的密钥。请核对地址并挑选正确的密钥。</translation>
    </message>
    <message>
        <source>Recipient %1</source>
        <translation>收件人 %1</translation>
    </message>
    <message>
        <source>Address</source>
        <translation>地址</translation>
    </message>
    <message>
        <source>No key for this address.</source>
        <translation>没有此地址的密钥。</translation>
    </message>
</context>
<context>
    <name>KeyTextPage</name>
    <message>
        <source>Copy to clipboard</source>
        <translation>复制到剪贴板</translation>
    </message>
</context>
<context>
    <name>KeysPage</name>
    <message>
        <source>Generate new key…</source>
        <translation>生成新密钥…</translation>
    </message>
    <message>
        <source>Generating a 4096-bit key — this can take a minute…</source>
        <translation>正在生成 4096 位密钥——这可能需要一分钟…</translation>
    </message>
    <message>
        <source>New key created: %1</source>
        <translation>已创建新密钥：%1</translation>
    </message>
    <message>
        <source>New key created.</source>
        <translation>已创建新密钥。</translation>
    </message>
    <message>
        <source>Key generation failed: %1</source>
        <translation>密钥生成失败：%1</translation>
    </message>
    <message>
        <source>Creates a new RSA-4096 OpenPGP key (signing + encryption) in your keyring. Highest security; the passphrase is mandatory.</source>
        <translation>在你的密钥环中创建一个新的 RSA-4096 OpenPGP 密钥（签名 + 加密）。安全性最高；必须设置密码短语。</translation>
    </message>
    <message>
        <source>Imported %1 key(s)</source>
        <translation>已导入 %1 个密钥</translation>
    </message>
    <message>
        <source>Import failed: %1</source>
        <translation>导入失败：%1</translation>
    </message>
    <message>
        <source>Key deleted</source>
        <translation>密钥已删除</translation>
    </message>
    <message>
        <source>Delete failed: %1</source>
        <translation>删除失败：%1</translation>
    </message>
    <message>
        <source>Import PGP key</source>
        <translation>导入 PGP 密钥</translation>
    </message>
    <message>
        <source>Import</source>
        <translation>导入</translation>
    </message>
    <message>
        <source>Paste public key block</source>
        <translation>粘贴公钥块</translation>
    </message>
    <message>
        <source>Import from file…</source>
        <translation>从文件导入…</translation>
    </message>
    <message>
        <source>Paste key…</source>
        <translation>粘贴密钥…</translation>
    </message>
    <message>
        <source>PGP Keys</source>
        <translation>PGP 密钥</translation>
    </message>
    <message>
        <source>Keyring: %1</source>
        <translation>密钥环：%1</translation>
    </message>
    <message>
        <source>Show / export public key</source>
        <translation>显示／导出公钥</translation>
    </message>
    <message>
        <source>Delete key (incl. secret)</source>
        <translation>删除密钥（含私钥）</translation>
    </message>
    <message>
        <source>Delete key</source>
        <translation>删除密钥</translation>
    </message>
    <message>
        <source>Deleting</source>
        <translation>正在删除</translation>
    </message>
    <message>
        <source>private</source>
        <translation>私钥</translation>
    </message>
    <message>
        <source>revoked</source>
        <translation>已吊销</translation>
    </message>
    <message>
        <source>expired</source>
        <translation>已过期</translation>
    </message>
    <message>
        <source>created </source>
        <translation>创建于 </translation>
    </message>
    <message>
        <source>expires </source>
        <translation>到期 </translation>
    </message>
    <message>
        <source>No keys</source>
        <translation>没有密钥</translation>
    </message>
    <message>
        <source>Generate PGP key</source>
        <translation>生成 PGP 密钥</translation>
    </message>
    <message>
        <source>Really delete this key?</source>
        <translation>确定要删除此密钥吗？</translation>
    </message>
    <message>
        <source>This includes your PRIVATE key. Without a backup it cannot be recovered.</source>
        <translation>这包括你的私钥。没有备份就无法恢复。</translation>
    </message>
    <message>
        <source>The public key will be removed from your keyring.</source>
        <translation>公钥将从你的密钥环中移除。</translation>
    </message>
    <message>
        <source>Delete</source>
        <translation>删除</translation>
    </message>
    <message>
        <source>Pull down to create your own key, or to import one</source>
        <translation>下拉以生成自己的密钥，或导入一个密钥</translation>
    </message>
</context>
<context>
    <name>MailAccountsPage</name>
    <message>
        <source>About</source>
        <translation>关于</translation>
    </message>
    <message>
        <source>New message</source>
        <translation>写邮件</translation>
    </message>
    <message>
        <source>PGP keys</source>
        <translation>PGP 密钥</translation>
    </message>
    <message>
        <source>S/MIME certificates</source>
        <translation>S/MIME 证书</translation>
    </message>
    <message>
        <source>Sync all inboxes</source>
        <translation>同步所有收件箱</translation>
    </message>
    <message>
        <source>SF-Mail</source>
        <translation>SF-Mail</translation>
    </message>
    <message>
        <source>Syncing…</source>
        <translation>正在同步…</translation>
    </message>
    <message>
        <source>Combined inbox</source>
        <translation>合并收件箱</translation>
    </message>
    <message>
        <source>Show folders</source>
        <translation>显示文件夹</translation>
    </message>
    <message>
        <source>Remove as default sender</source>
        <translation>取消默认发件人</translation>
    </message>
    <message>
        <source>Set as default sender</source>
        <translation>设为默认发件人</translation>
    </message>
    <message>
        <source>unread</source>
        <translation>未读</translation>
    </message>
    <message>
        <source>No e-mail accounts</source>
        <translation>没有邮件账户</translation>
    </message>
    <message>
        <source>Add an account in the system settings first</source>
        <translation>请先在系统设置中添加账户</translation>
    </message>
    <message>
        <source>Inbox</source>
        <translation>收件箱</translation>
    </message>
    <message numerus="yes">
        <source>Trying again in %n minute(s) (attempt %1 of %2).</source>
        <translation>
            <numerusform>%n 分钟后重试（第 %1 次，共 %2 次）。</numerusform>
        </translation>
    </message>
    <message>
        <source>Sending stopped: %1</source>
        <translation>发送已中止：%1</translation>
    </message>
    <message numerus="yes">
        <source>%n message(s) not sent yet</source>
        <translation>
            <numerusform>尚有 %n 封邮件未发送</numerusform>
        </translation>
    </message>
    <message>
        <source>Tap to try sending again.</source>
        <translation>点按可再次尝试发送。</translation>
    </message>
    <message>
        <source>Remembered addresses</source>
        <translation>已记住的地址</translation>
    </message>
    <message>
        <source>Sending stopped: the system refused this account&apos;s sign-in for outgoing mail. SF-Mail no longer retries on its own — each attempt would flag the account again. Check the account under Settings → Accounts, then tap here to send.</source>
        <translation>发送已中止：系统拒绝了此账户用于发件的登录。SF-Mail 不再自动重试——每次尝试都会让该账户再次被标记。请在“设置 → 账户”中检查该账户，然后点按此处发送。</translation>
    </message>
    <message>
        <source>Sending stopped: the last automatic attempt failed as well. Tap here to try again when the connection is back.</source>
        <translation>发送已中止：最后一次自动尝试也失败了。连接恢复后，点按此处再试一次。</translation>
    </message>
</context>
<context>
    <name>MailRetrievalPage</name>
    <message>
        <source>Clear recorded lines</source>
        <translation>清除已记录的条目</translation>
    </message>
    <message>
        <source>Refresh</source>
        <translation>刷新</translation>
    </message>
    <message>
        <source>When mail stops arriving</source>
        <translation>收不到邮件时</translation>
    </message>
    <message>
        <source>If your accounts fall silent — nothing new for hours or days, while the same mailbox clearly has new messages when you look at it elsewhere — this page explains what is happening.</source>
        <translation>如果您的账户陷入沉默 —— 数小时甚至数天没有新邮件，而在别处查看同一个邮箱时明明有新消息 —— 本页会说明正在发生什么。</translation>
    </message>
    <message>
        <source>This page is a temporary fix. The fault is not in this app, and the correction for it already exists in the operating system. As soon as a system update brings a working fix to this device, this page and its button will be removed from the app.</source>
        <translation>本页只是临时的权宜之计。故障不在本应用之中，针对它的修正在操作系统里已经存在。一旦系统更新把可用的修复带到本设备，本页及其按钮就会从应用中移除。</translation>
    </message>
    <message>
        <source>Where this comes from</source>
        <translation>问题从何而来</translation>
    </message>
    <message>
        <source>Collecting mail is not this app&apos;s work. Every mail application on this device asks the same system service to talk to your mail servers; this app only asks it for messages and shows what comes back.

That service limits how many mailboxes may be watched for new mail at the same time, and it miscounts them: a connection that drops does not reliably give its reservation back. After a few days the count has crept past the limit, and from then on the service refuses to open any such connection at all — for every account at once. An account that waits for new mail to be announced, rather than fetching on a timer, then receives nothing until the service is restarted.

No application can prevent this or reset that count. What this app can do is tell you, instead of leaving you with an empty mailbox and no explanation.</source>
        <translation>收取邮件并不是本应用的工作。本设备上的每一个邮件程序，都委托同一个系统服务与您的邮件服务器通信；本应用只是向它索取邮件，并显示返回的内容。

该服务限制了同时可以监视新邮件的邮箱数量，而且它数错了：断开的连接不一定会可靠地把占用的名额归还。几天之后，计数悄悄越过了上限，从那时起，该服务就完全不再打开任何这类连接 —— 而且是所有账户一起。那些等待新邮件通知、而不是按固定间隔收取的账户，在服务重新启动之前便什么也收不到。

任何应用都无法阻止这种情况，也无法重置这个计数。本应用能做的，是把情况告诉您，而不是让您面对一个空邮箱却得不到任何解释。</translation>
    </message>
    <message>
        <source>On this device</source>
        <translation>在本设备上</translation>
    </message>
    <message>
        <source>Mail accounts</source>
        <translation>邮件账户</translation>
    </message>
    <message>
        <source>Mailboxes watched</source>
        <translation>受监视的邮箱</translation>
    </message>
    <message>
        <source>%1 of at most %2</source>
        <translation>%1 个，最多 %2 个</translation>
    </message>
    <message>
        <source>Announced mail only</source>
        <translation>仅等待新邮件通知</translation>
    </message>
    <message>
        <source>Every watched mailbox holds one connection. The limit of %1 is built into the system service and cannot be changed. It is counted across all accounts together, which is why one account running out takes the others down with it. Accounts listed as &quot;announced mail only&quot; have no timed fetch to fall back on.</source>
        <translation>每个受监视的邮箱都会占用一个连接。%1 这个上限固化在系统服务之中，无法更改。它把所有账户放在一起计数，所以一个账户用尽名额，会把其他账户一并拖下水。列在“仅等待新邮件通知”下的账户，没有定时收取可以退而求其次。</translation>
    </message>
    <message>
        <source>What this app was told</source>
        <translation>本应用得知的情况</translation>
    </message>
    <message>
        <source>Nothing recorded. These are the failures the mail service reports back to this app; they are kept even while debug logging is off, because a fault like this is noticed long after it happened.</source>
        <translation>没有记录。这里显示的是邮件服务回报给本应用的错误；即使关闭了调试记录，它们也会被保留，因为这类故障往往在发生很久之后才被察觉。</translation>
    </message>
    <message>
        <source>What helps</source>
        <translation>有什么办法</translation>
    </message>
    <message>
        <source>The count lives in that service and nowhere else, so restarting it is the whole remedy. Nothing is lost: your mail sits in the message store and the service comes straight back up. A transfer running at that moment is picked up again afterwards.</source>
        <translation>这个计数只存在于该服务之中，别处都没有，所以重新启动它就是全部的补救办法。不会丢失任何东西：您的邮件保存在消息存储里，服务随即又会启动起来。此刻正在进行的传输，之后会重新继续。</translation>
    </message>
    <message>
        <source>Restart the mail service</source>
        <translation>重新启动邮件服务</translation>
    </message>
    <message>
        <source>Restarted. Give it a moment, then fetch mail again.</source>
        <translation>已重新启动。请稍候片刻，然后再次收取邮件。</translation>
    </message>
    <message>
        <source>Could not restart it: %1</source>
        <translation>无法重新启动：%1</translation>
    </message>
    <message>
        <source>Restarting the device does the same thing.

If it keeps coming back, give at least one account a fetch interval in the system&apos;s account settings instead of letting it wait for announced mail alone. A timed fetch does not use these connections and keeps working when the service refuses them.

Should the button above not get through, the same can be done from a terminal:</source>
        <translation>重新启动设备也能达到同样的效果。

如果问题一再出现，请在系统的账户设置中，至少为一个账户设定收取间隔，而不要让它只等待新邮件通知。定时收取不会使用这些连接，在服务拒绝连接时仍能继续工作。

如果上面的按钮没有奏效，也可以在终端中做同样的事:</translation>
    </message>
    <message>
        <source>Already repaired at the source</source>
        <translation>在源头已经修复</translation>
    </message>
    <message>
        <source>The fault is known and has already been corrected in the operating system&apos;s own source code (bug JB#64979, September 2026): the counting was dropped altogether, and a device now uses as many watched mailboxes as it can get instead of refusing all of them. That correction is not in the system version running here, so it should reach this device with a future Sailfish OS update — and this page becomes pointless.</source>
        <translation>该故障已为人所知，并且在操作系统自身的源代码中已经得到修正（缺陷 JB#64979，2026 年 9 月）：计数被彻底取消，设备如今会尽可能多地使用受监视的邮箱，而不是把它们全部拒绝。这项修正并不在此处运行的系统版本中，因此它应当随今后的一次 Sailfish OS 更新到达本设备 —— 届时本页也就多余了。</translation>
    </message>
    <message>
        <source>Restarting the mail service</source>
        <translation>正在重新启动邮件服务</translation>
    </message>
</context>
<context>
    <name>MailService</name>
    <message>
        <source>no connection to the session bus</source>
        <translation>无法连接到会话总线</translation>
    </message>
    <message>
        <source>refused, without a reason given</source>
        <translation>被拒绝，且未说明原因</translation>
    </message>
</context>
<context>
    <name>MessageListPage</name>
    <message>
        <source>Inbox</source>
        <translation>收件箱</translation>
    </message>
    <message>
        <source>Templates</source>
        <translation>模板</translation>
    </message>
    <message>
        <source>Syncing…</source>
        <translation>正在同步…</translation>
    </message>
    <message>
        <source>New message</source>
        <translation>写邮件</translation>
    </message>
    <message>
        <source>Folders</source>
        <translation>文件夹</translation>
    </message>
    <message>
        <source>Sync</source>
        <translation>同步</translation>
    </message>
    <message>
        <source>Deleting</source>
        <translation>正在删除</translation>
    </message>
    <message>
        <source>Mark as unread</source>
        <translation>标为未读</translation>
    </message>
    <message>
        <source>Mark as read</source>
        <translation>标为已读</translation>
    </message>
    <message>
        <source>Edit</source>
        <translation>编辑</translation>
    </message>
    <message>
        <source>Mark all as read</source>
        <translation>全部标为已读</translation>
    </message>
    <message>
        <source>Empty Trash</source>
        <translation>清空废纸篓</translation>
    </message>
    <message>
        <source>Empty Trash?</source>
        <translation>清空废纸篓？</translation>
    </message>
    <message>
        <source>All messages in Trash will be permanently deleted.</source>
        <translation>废纸篓中的所有邮件都将被永久删除。</translation>
    </message>
    <message>
        <source>Empty</source>
        <translation>清空</translation>
    </message>
    <message>
        <source>Select messages</source>
        <translation>选择邮件</translation>
    </message>
    <message>
        <source>Selected: %1</source>
        <translation>已选择：%1</translation>
    </message>
    <message>
        <source>Tap messages to select</source>
        <translation>点按邮件进行选择</translation>
    </message>
    <message>
        <source>Cancel</source>
        <translation>取消</translation>
    </message>
    <message>
        <source>Select all</source>
        <translation>全选</translation>
    </message>
    <message>
        <source>Deselect all</source>
        <translation>取消全选</translation>
    </message>
    <message>
        <source>Mark selected as read</source>
        <translation>将所选标为已读</translation>
    </message>
    <message>
        <source>Mark selected as unread</source>
        <translation>将所选标为未读</translation>
    </message>
    <message>
        <source>Delete selected</source>
        <translation>删除所选</translation>
    </message>
    <message>
        <source>Deleting %1</source>
        <translation>正在删除 %1</translation>
    </message>
    <message>
        <source>Delete</source>
        <translation>删除</translation>
    </message>
    <message>
        <source>(no subject)</source>
        <translation>（无主题）</translation>
    </message>
    <message>
        <source>Loading inbox…</source>
        <translation>正在载入收件箱…</translation>
    </message>
    <message>
        <source>No messages</source>
        <translation>没有邮件</translation>
    </message>
    <message>
        <source>Pull down to sync</source>
        <translation>下拉以同步</translation>
    </message>
    <message>
        <source>(header only)</source>
        <translation>（仅信头）</translation>
    </message>
    <message>
        <source>Move to folder…</source>
        <translation>移动到文件夹…</translation>
    </message>
    <message>
        <source>Move selected…</source>
        <translation>移动所选…</translation>
    </message>
    <message>
        <source>Failed — trying again in a minute (%1/%2)</source>
        <translation>失败——一分钟后重试 (%1/%2)</translation>
    </message>
    <message>
        <source>Failed — trying again in %1 minutes (%2/%3)</source>
        <translation>失败——%1 分钟后重试 (%2/%3)</translation>
    </message>
    <message>
        <source>Not sent. The server refused it — use Send again after fixing the cause.</source>
        <translation>未发送。服务器拒绝了它——排除原因后请使用“再次发送”。</translation>
    </message>
    <message>
        <source>Send again</source>
        <translation>再次发送</translation>
    </message>
    <message>
        <source>Sending again…</source>
        <translation>正在再次发送…</translation>
    </message>
    <message>
        <source>Sync this folder?</source>
        <translation>同步此文件夹？</translation>
    </message>
    <message numerus="yes">
        <source>The server has never announced a message for this folder. If it reports the folder as empty, the %n message(s) kept here are deleted for good — there is no undo and no second copy.</source>
        <translation>
            <numerusform>服务器从未为此文件夹通告过任何邮件。若它将该文件夹报告为空，此处保存的 %n 封邮件将被永久删除——无法撤销，也没有第二份副本。</numerusform>
        </translation>
    </message>
    <message>
        <source>Sync anyway</source>
        <translation>仍然同步</translation>
    </message>
    <message numerus="yes">
        <source>%n message(s) removed: the server no longer has them</source>
        <translation>
            <numerusform>已移除 %n 封邮件：服务器上已不存在</numerusform>
        </translation>
    </message>
    <message>
        <source>Encrypted</source>
        <translation>已加密</translation>
    </message>
    <message>
        <source>Not sent. The system refused the account&apos;s sign-in for outgoing mail — check the account under Settings → Accounts, then use Send again.</source>
        <translation>未发送。系统拒绝了该账户用于发件的登录——请在“设置 → 账户”中检查该账户，然后使用“再次发送”。</translation>
    </message>
    <message>
        <source>Not sent. The last automatic attempt failed as well — use Send again when the connection is back.</source>
        <translation>未发送。最后一次自动尝试也失败了——连接恢复后请使用“再次发送”。</translation>
    </message>
    <message>
        <source>Search</source>
        <translation>搜索</translation>
    </message>
</context>
<context>
    <name>MessagePage</name>
    <message>
        <source>bcc</source>
        <translation>密送</translation>
    </message>
    <message>
        <source>hidden from the other recipients</source>
        <translation>其他收件人看不到</translation>
    </message>
    <message>
        <source>Decrypted</source>
        <translation>已解密</translation>
    </message>
    <message>
        <source>(no text — see attachments below)</source>
        <translation>（无正文——见下方附件）</translation>
    </message>
    <message>
        <source>Decrypted — %1 attachment(s)</source>
        <translation>已解密——%1 个附件</translation>
    </message>
    <message>
        <source>Imported %1 key(s) into your keyring.</source>
        <translation>已将 %1 个密钥导入密钥环。</translation>
    </message>
    <message>
        <source>Key import failed: %1</source>
        <translation>密钥导入失败：%1</translation>
    </message>
    <message>
        <source>Your certificate isn&apos;t installed yet — open “S/MIME certificates” in the menu to import your .p12</source>
        <translation>你的证书尚未安装——请在菜单中打开“S/MIME 证书”导入你的 .p12</translation>
    </message>
    <message>
        <source>Decrypt failed: %1</source>
        <translation>解密失败：%1</translation>
    </message>
    <message>
        <source>Sender certificate imported</source>
        <translation>已导入发件人证书</translation>
    </message>
    <message>
        <source>Import: %1</source>
        <translation>导入：%1</translation>
    </message>
    <message>
        <source>Encrypted part not found</source>
        <translation>未找到加密部分</translation>
    </message>
    <message>
        <source>Downloading encrypted part…</source>
        <translation>正在下载加密部分…</translation>
    </message>
    <message>
        <source>Downloading key…</source>
        <translation>正在下载密钥…</translation>
    </message>
    <message>
        <source>No PGP key found in this message — the sender did not include their public key. Get it from a keyserver or import the .asc file via the Keys page.</source>
        <translation>本邮件中没有 PGP 密钥——发件人未附上自己的公钥。请从密钥服务器获取，或在密钥页面导入 .asc 文件。</translation>
    </message>
    <message>
        <source>Signature: decrypt first</source>
        <translation>签名：请先解密</translation>
    </message>
    <message>
        <source>Valid signature</source>
        <translation>签名有效</translation>
    </message>
    <message>
        <source>INVALID signature</source>
        <translation>签名无效</translation>
    </message>
    <message>
        <source>Signature from expired key</source>
        <translation>签名来自已过期的密钥</translation>
    </message>
    <message>
        <source>Public key missing — cannot verify</source>
        <translation>缺少公钥——无法验证</translation>
    </message>
    <message>
        <source>Delete</source>
        <translation>删除</translation>
    </message>
    <message>
        <source>Deleting message</source>
        <translation>正在删除邮件</translation>
    </message>
    <message>
        <source>Show header</source>
        <translation>显示信头</translation>
    </message>
    <message>
        <source>Encryption info</source>
        <translation>加密信息</translation>
    </message>
    <message>
        <source>S/MIME certificates…</source>
        <translation>S/MIME 证书…</translation>
    </message>
    <message>
        <source>Download full message</source>
        <translation>下载完整邮件</translation>
    </message>
    <message>
        <source>Reply</source>
        <translation>回复</translation>
    </message>
    <message>
        <source>(no subject)</source>
        <translation>（无主题）</translation>
    </message>
    <message>
        <source>to</source>
        <translation>收件人</translation>
    </message>
    <message>
        <source>Encrypted message</source>
        <translation>加密邮件</translation>
    </message>
    <message>
        <source>Decrypting…</source>
        <translation>正在解密…</translation>
    </message>
    <message>
        <source>Decryption failed</source>
        <translation>解密失败</translation>
    </message>
    <message>
        <source>Encrypted</source>
        <translation>已加密</translation>
    </message>
    <message>
        <source>Format: PGP/MIME</source>
        <translation>格式：PGP/MIME</translation>
    </message>
    <message>
        <source>Decrypt</source>
        <translation>解密</translation>
    </message>
    <message>
        <source>To decrypt this message</source>
        <translation>用于解密这封邮件</translation>
    </message>
    <message>
        <source>Inline PGP message</source>
        <translation>内联 PGP 邮件</translation>
    </message>
    <message>
        <source>Inline PGP signature</source>
        <translation>内联 PGP 签名</translation>
    </message>
    <message>
        <source>Format: Inline PGP</source>
        <translation>格式：内联 PGP</translation>
    </message>
    <message>
        <source>Verify</source>
        <translation>验证</translation>
    </message>
    <message>
        <source>Encrypted S/MIME message</source>
        <translation>加密的 S/MIME 邮件</translation>
    </message>
    <message>
        <source>Format: S/MIME (PKI)</source>
        <translation>格式：S/MIME（PKI）</translation>
    </message>
    <message>
        <source>To decrypt this S/MIME message</source>
        <translation>用于解密这封 S/MIME 邮件</translation>
    </message>
    <message>
        <source>Import sender&apos;s certificate</source>
        <translation>导入发件人的证书</translation>
    </message>
    <message>
        <source>(empty — pull down to download)</source>
        <translation>（空——下拉以下载）</translation>
    </message>
    <message>
        <source>Decrypted attachments (%1)</source>
        <translation>已解密的附件 (%1)</translation>
    </message>
    <message>
        <source>Attachments (%1)</source>
        <translation>附件 (%1)</translation>
    </message>
    <message>
        <source>Import sender&apos;s key</source>
        <translation>导入发件人的密钥</translation>
    </message>
    <message>
        <source>Unusually large attachment detected. Expecting a larger e-mail? You can load it once without the size limit.</source>
        <translation>检测到异常大的附件。你在等一封较大的邮件吗？可以一次性不受大小限制地载入它。</translation>
    </message>
    <message>
        <source>Load without limit (15 min)</source>
        <translation>不受限制地载入（15 分钟）</translation>
    </message>
    <message>
        <source>Saved to %1</source>
        <translation>已保存到 %1</translation>
    </message>
    <message>
        <source>Could not save the attachment</source>
        <translation>无法保存附件</translation>
    </message>
    <message>
        <source>Save to folder</source>
        <translation>保存到文件夹</translation>
    </message>
    <message>
        <source>Open with…</source>
        <translation>打开方式…</translation>
    </message>
    <message>
        <source>Save as…</source>
        <translation>另存为…</translation>
    </message>
    <message>
        <source>Downloading the full message…</source>
        <translation>正在下载完整邮件…</translation>
    </message>
    <message>
        <source>The message is already fully downloaded.</source>
        <translation>该邮件已经完整下载。</translation>
    </message>
    <message>
        <source>Message downloaded.</source>
        <translation>邮件已下载。</translation>
    </message>
    <message>
        <source>Pull down “Download full message” to load the attachment(s).</source>
        <translation>请下拉“下载完整邮件”以载入附件。</translation>
    </message>
    <message>
        <source>Downloading attachment…</source>
        <translation>正在下载附件…</translation>
    </message>
    <message>
        <source>Could not load the attachment</source>
        <translation>无法载入附件</translation>
    </message>
    <message>
        <source>Could not open the attachment</source>
        <translation>无法打开附件</translation>
    </message>
    <message>
        <source>Show plain text</source>
        <translation>显示纯文本</translation>
    </message>
    <message>
        <source>Show simple HTML (no external content loaded)</source>
        <translation>显示简易 HTML（不载入外部内容）</translation>
    </message>
    <message>
        <source>Move to folder…</source>
        <translation>移动到文件夹…</translation>
    </message>
    <message>
        <source>No certificate to import: %1</source>
        <translation>没有可导入的证书：%1</translation>
    </message>
    <message>
        <source>These certificates came with this message. Nothing is stored until you confirm.</source>
        <translation>这些证书随本邮件一同送达。在你确认之前不会保存任何内容。</translation>
    </message>
    <message>
        <source>S/MIME message with a signature</source>
        <translation>带签名的 S/MIME 邮件</translation>
    </message>
    <message>
        <source>✓ Valid signature from %1</source>
        <translation>✓ 来自 %1 的有效签名</translation>
    </message>
    <message>
        <source>Signature is mathematically valid (%1), but you have not trusted the authority that issued the certificate.</source>
        <translation>签名在数学上是有效的 (%1)，但你尚未信任签发该证书的机构。</translation>
    </message>
    <message>
        <source>⚠ INVALID signature — this message was altered after signing, or the signature is forged.</source>
        <translation>⚠ 签名无效——这封邮件在签名之后被改动过，或者签名是伪造的。</translation>
    </message>
    <message>
        <source>Signed, but the signer&apos;s certificate is missing — the signature cannot be checked.</source>
        <translation>已签名，但缺少签名者的证书——无法检验签名。</translation>
    </message>
    <message>
        <source>The signature could not be checked.</source>
        <translation>无法检验该签名。</translation>
    </message>
    <message>
        <source>Signature not checked yet.</source>
        <translation>尚未检验签名。</translation>
    </message>
    <message>
        <source>✓ Good signature from %1</source>
        <translation>✓ 来自 %1 的正确签名</translation>
    </message>
    <message>
        <source>⚠ Good signature, but from %1 — NOT the sender&apos;s address (%2)</source>
        <translation>⚠ 签名本身正确，但来自 %1——不是发件人地址 (%2)</translation>
    </message>
    <message>
        <source>⚠ BAD signature — this message was altered or forged.</source>
        <translation>⚠ 签名错误——这封邮件被改动过或是伪造的。</translation>
    </message>
    <message>
        <source>Signed, but the signer&apos;s key is missing — cannot verify.</source>
        <translation>已签名，但缺少签名者的密钥——无法验证。</translation>
    </message>
    <message>
        <source>⚠ Signed with a REVOKED key (%1) — the owner withdrew it.</source>
        <translation>⚠ 用一个已吊销的密钥 (%1) 签名——其所有者已将它撤回。</translation>
    </message>
    <message>
        <source>Signed with an EXPIRED key (%1).</source>
        <translation>用一个已过期的密钥 (%1) 签名。</translation>
    </message>
    <message>
        <source>The signature has expired (%1).</source>
        <translation>该签名已过期 (%1)。</translation>
    </message>
    <message>
        <source>The message could not be downloaded — no connection?</source>
        <translation>无法下载这封邮件——是否没有网络连接？</translation>
    </message>
    <message>
        <source>Could not download the message — no connection?</source>
        <translation>无法下载这封邮件——是否没有网络连接？</translation>
    </message>
    <message>
        <source>Remember %1</source>
        <translation>记住 %1</translation>
    </message>
    <message>
        <source>Address remembered</source>
        <translation>地址已记住</translation>
    </message>
    <message>
        <source>Remembered addresses</source>
        <translation>已记住的地址</translation>
    </message>
    <message>
        <source>%1 is already remembered</source>
        <translation>%1 已在记忆列表中</translation>
    </message>
    <message>
        <source>Signed, but this device&apos;s mail storage no longer holds the message exactly as it was sent — the signature cannot be checked here. This says nothing about whether the message is genuine.</source>
        <translation>已签名，但本设备的邮件存储已不再按发送时的原样保存这封邮件——无法在此检验签名。这并不说明邮件是否真实。</translation>
    </message>
    <message>
        <source>Signed (OpenPGP). SF-Mail cannot check this signature here: the device&apos;s mail storage does not keep the signed part exactly as it was sent.</source>
        <translation>已签名（OpenPGP）。SF-Mail 无法在此检验该签名：设备的邮件存储没有按发送时的原样保存已签名的部分。</translation>
    </message>
    <message>
        <source>Signed with several different certificates. SF-Mail shows only a single signature as valid — check the message by other means.</source>
        <translation>用多个不同的证书签名。SF-Mail 只会将单个签名显示为有效——请通过其他方式核实这封邮件。</translation>
    </message>
    <message>
        <source>Selected text is copied to the clipboard.</source>
        <translation>所选文本会复制到剪贴板。</translation>
    </message>
    <message>
        <source>Done</source>
        <translation>完成</translation>
    </message>
    <message>
        <source>Decrypt the message first, then forward it.</source>
        <translation>请先解密邮件，然后再转发。</translation>
    </message>
    <message>
        <source>Loading the attachments for forwarding…</source>
        <translation>正在加载要转发的附件…</translation>
    </message>
    <message>
        <source>Forwarded message</source>
        <translation>转发的邮件</translation>
    </message>
    <message>
        <source>From:</source>
        <translation>发件人：</translation>
    </message>
    <message>
        <source>Date:</source>
        <translation>日期：</translation>
    </message>
    <message>
        <source>Subject:</source>
        <translation>主题：</translation>
    </message>
    <message>
        <source>To:</source>
        <translation>收件人：</translation>
    </message>
    <message>
        <source>Cc:</source>
        <translation>抄送：</translation>
    </message>
    <message>
        <source>Forward</source>
        <translation>转发</translation>
    </message>
    <message>
        <source>The message is not completely on the device, so it cannot be forwarded unchanged.</source>
        <translation>邮件未完整保存在设备上，因此无法原样转发。</translation>
    </message>
    <message>
        <source>The answer could not be sent: %1</source>
        <translation>无法发送答复：%1</translation>
    </message>
    <message>
        <source>The answer is in the outbox and is being sent.</source>
        <translation>答复已在发件箱中，正在发送。</translation>
    </message>
    <message>
        <source>Invitation</source>
        <translation>邀请</translation>
    </message>
    <message>
        <source>The organizer cancelled this event</source>
        <translation>组织者已取消此活动</translation>
    </message>
    <message>
        <source>Answer to an invitation</source>
        <translation>对邀请的答复</translation>
    </message>
    <message>
        <source>Calendar event</source>
        <translation>日历活动</translation>
    </message>
    <message>
        <source>Accepted</source>
        <translation>已接受</translation>
    </message>
    <message>
        <source>Tentatively accepted</source>
        <translation>暂时接受</translation>
    </message>
    <message>
        <source>Declined</source>
        <translation>已拒绝</translation>
    </message>
    <message>
        <source>I would like to suggest another time for this event:</source>
        <translation>我想为此活动提议其他时间：</translation>
    </message>
    <message>
        <source>My suggestion:</source>
        <translation>我的提议：</translation>
    </message>
    <message>
        <source>Another time: %1</source>
        <translation>其他时间：%1</translation>
    </message>
    <message>
        <source>Its content is not on the device yet. If it does not appear, pull down and choose “Download full message”.</source>
        <translation>内容尚未下载到设备。如果没有出现，请下拉并选择“下载完整邮件”。</translation>
    </message>
    <message>
        <source>Repeating event — an answer applies to the whole series.</source>
        <translation>重复活动 — 答复适用于整个系列。</translation>
    </message>
    <message>
        <source>A single date of a repeating event.</source>
        <translation>重复活动中的单次日期。</translation>
    </message>
    <message>
        <source>Organizer: %1</source>
        <translation>组织者：%1</translation>
    </message>
    <message>
        <source>If the event is in your calendar, remove it there.</source>
        <translation>如果该活动在您的日历中，请在那里将其删除。</translation>
    </message>
    <message>
        <source>Your last answer: %1</source>
        <translation>您上次的答复：%1</translation>
    </message>
    <message>
        <source>Accept</source>
        <translation>接受</translation>
    </message>
    <message>
        <source>Tentative</source>
        <translation>暂定</translation>
    </message>
    <message>
        <source>Decline</source>
        <translation>拒绝</translation>
    </message>
    <message>
        <source>Suggest another time</source>
        <translation>提议其他时间</translation>
    </message>
    <message>
        <source>Open in calendar</source>
        <translation>在日历中打开</translation>
    </message>
    <message>
        <source>The message could not be prepared for forwarding.</source>
        <translation>无法准备要转发的邮件。</translation>
    </message>
</context>
<context>
    <name>PassphraseDialog</name>
    <message>
        <source>OK</source>
        <translation>确定</translation>
    </message>
    <message>
        <source>Passphrase</source>
        <translation>密码短语</translation>
    </message>
    <message>
        <source>Secret key passphrase</source>
        <translation>私钥的密码短语</translation>
    </message>
    <message>
        <source>After import, the key lives safely in the app&apos;s encrypted keyring. The file you imported stays where you picked it (e.g. Downloads), outside the app sandbox, where other apps could read it — so it is no longer needed on the device. If you have a backup elsewhere, delete it here.</source>
        <translation>导入后，密钥会安全地保存在应用的加密密钥环中。你导入的文件仍留在你选择它的位置（例如“下载”），那里位于应用沙箱之外，其他应用可能读取它——所以设备上不再需要它。如果你在别处有备份，可以在此把它删除。</translation>
    </message>
    <message>
        <source>Delete the import file after import</source>
        <translation>导入后删除该导入文件</translation>
    </message>
    <message>
        <source>Only if you have another backup. This cannot be undone.</source>
        <translation>仅当你另有备份时才这样做。此操作无法撤销。</translation>
    </message>
    <message>
        <source>Leave empty if the key has no passphrase.</source>
        <translation>如果密钥没有密码短语，请留空。</translation>
    </message>
</context>
<context>
    <name>RememberAddressDialog</name>
    <message>
        <source>Remember</source>
        <translation>记住</translation>
    </message>
    <message>
        <source>Cancel</source>
        <translation>取消</translation>
    </message>
    <message>
        <source>Add to remembered addresses?</source>
        <translation>添加到已记住的地址？</translation>
    </message>
</context>
<context>
    <name>RememberedAddressesPage</name>
    <message>
        <source>Add address</source>
        <translation>添加地址</translation>
    </message>
    <message>
        <source>Remembered addresses</source>
        <translation>已记住的地址</translation>
    </message>
    <message>
        <source>Forgetting</source>
        <translation>正在移除</translation>
    </message>
    <message>
        <source>Edit</source>
        <translation>编辑</translation>
    </message>
    <message>
        <source>Forget</source>
        <translation>忘记</translation>
    </message>
    <message>
        <source>No remembered addresses</source>
        <translation>没有已记住的地址</translation>
    </message>
    <message>
        <source>Press and hold an address in a message to add it here</source>
        <translation>长按邮件中的地址即可添加到此处</translation>
    </message>
    <message>
        <source>Save</source>
        <translation>保存</translation>
    </message>
    <message>
        <source>Cancel</source>
        <translation>取消</translation>
    </message>
    <message>
        <source>Remembered address</source>
        <translation>已记住的地址</translation>
    </message>
    <message>
        <source>Name</source>
        <translation>姓名</translation>
    </message>
    <message>
        <source>E-mail address</source>
        <translation>电子邮件地址</translation>
    </message>
    <message>
        <source>name@example.com</source>
        <translation>name@example.com</translation>
    </message>
</context>
<context>
    <name>SmimeCertsPage</name>
    <message>
        <source>Root CA</source>
        <translation>根 CA</translation>
    </message>
    <message>
        <source>Intermediate CA</source>
        <translation>中间 CA</translation>
    </message>
    <message>
        <source>Your encryption certificate</source>
        <translation>你的加密证书</translation>
    </message>
    <message>
        <source>Your signing certificate</source>
        <translation>你的签名证书</translation>
    </message>
    <message>
        <source>Certificate</source>
        <translation>证书</translation>
    </message>
    <message>
        <source>Import certificate from file…</source>
        <translation>从文件导入证书…</translation>
    </message>
    <message>
        <source>S/MIME certificates</source>
        <translation>S/MIME 证书</translation>
    </message>
    <message>
        <source>gpgsm</source>
        <translation>gpgsm</translation>
    </message>
    <message>
        <source>ready</source>
        <translation>就绪</translation>
    </message>
    <message>
        <source>NOT FOUND</source>
        <translation>未找到</translation>
    </message>
    <message>
        <source>store: </source>
        <translation>存储: </translation>
    </message>
    <message>
        <source>Certificates (%1)</source>
        <translation>证书 (%1)</translation>
    </message>
    <message>
        <source>(no subject)</source>
        <translation>（无主题）</translation>
    </message>
    <message>
        <source>Show / export certificate</source>
        <translation>显示／导出证书</translation>
    </message>
    <message>
        <source>Log</source>
        <translation>日志</translation>
    </message>
    <message>
        <source>Select certificate (.p12 / .pfx / .pem / .crt / .p7b)</source>
        <translation>选择证书（.p12 / .pfx / .pem / .crt / .p7b）</translation>
    </message>
    <message>
        <source>Passphrase of the .p12 file</source>
        <translation>.p12 文件的密码短语</translation>
    </message>
    <message>
        <source>Delete certificate + private key</source>
        <translation>删除证书和私钥</translation>
    </message>
    <message>
        <source>Delete certificate</source>
        <translation>删除证书</translation>
    </message>
    <message>
        <source>Deleting certificate</source>
        <translation>正在删除证书</translation>
    </message>
    <message>
        <source>Generate new certificate…</source>
        <translation>生成新证书…</translation>
    </message>
    <message>
        <source>Generate S/MIME certificate</source>
        <translation>生成 S/MIME 证书</translation>
    </message>
    <message>
        <source>Creates a new self-signed RSA-4096 S/MIME certificate (signing + encryption) in your store. The recipient must trust it once, like a first key exchange. Highest security; the passphrase is mandatory.</source>
        <translation>在你的存储中创建一个新的自签名 RSA-4096 S/MIME 证书（签名 + 加密）。对方需要像首次交换密钥那样信任它一次。安全性最高；必须设置密码短语。</translation>
    </message>
    <message>
        <source>Generating a 4096-bit certificate — this can take a minute…</source>
        <translation>正在生成 4096 位证书——这可能需要一分钟…</translation>
    </message>
    <message>
        <source>Certificate backed up to %1</source>
        <translation>证书已备份到 %1</translation>
    </message>
    <message>
        <source>Backup failed — wrong passphrase?</source>
        <translation>备份失败——密码短语有误？</translation>
    </message>
    <message>
        <source>Back up as .p12 to Documents…</source>
        <translation>以 .p12 备份到“文档”…</translation>
    </message>
    <message>
        <source>Passphrase of this certificate</source>
        <translation>此证书的密码短语</translation>
    </message>
    <message>
        <source>Really delete this certificate?</source>
        <translation>确定要删除此证书吗？</translation>
    </message>
    <message>
        <source>This includes the PRIVATE key. Without a .p12 backup it cannot be recovered.</source>
        <translation>这包括私钥。没有 .p12 备份就无法恢复。</translation>
    </message>
    <message>
        <source>The certificate will be removed from your store.</source>
        <translation>该证书将从你的存储中移除。</translation>
    </message>
    <message>
        <source>Delete</source>
        <translation>删除</translation>
    </message>
    <message>
        <source>Import file deleted from the device.</source>
        <translation>导入文件已从设备上删除。</translation>
    </message>
    <message>
        <source>Could not delete the import file.</source>
        <translation>无法删除导入文件。</translation>
    </message>
    <message>
        <source>It is passphrase-protected but lies outside the app sandbox — copy it off-device and then delete it from the phone.</source>
        <translation>它有密码短语保护，但位于应用沙箱之外——请把它复制到设备之外，然后从手机上删除。</translation>
    </message>
    <message>
        <source>Do not prefer for encryption any more</source>
        <translation>不再优先用于加密</translation>
    </message>
    <message>
        <source>Prefer for encryption</source>
        <translation>优先用于加密</translation>
    </message>
    <message>
        <source>Read from the selected file. Nothing is stored until you confirm.</source>
        <translation>读自所选文件。在你确认之前不会保存任何内容。</translation>
    </message>
    <message>
        <source>No certificate found in that file: %1</source>
        <translation>该文件中未找到证书：%1</translation>
    </message>
    <message>
        <source>Delete all certificates…</source>
        <translation>删除所有证书…</translation>
    </message>
    <message>
        <source>Delete all certificates?</source>
        <translation>删除所有证书？</translation>
    </message>
    <message>
        <source>This removes every S/MIME certificate and every private key from this app&apos;s store. Mail encrypted to those keys can no longer be read. Certificates you backed up as .p12 can be imported again.</source>
        <translation>这会从本应用的存储中删除每一个 S/MIME 证书和每一个私钥。用这些密钥加密的邮件将无法再阅读。已备份为 .p12 的证书可以重新导入。</translation>
    </message>
    <message>
        <source>Delete everything</source>
        <translation>全部删除</translation>
    </message>
</context>
<context>
    <name>SmimeImportDialog</name>
    <message>
        <source>Import anyway</source>
        <translation>仍然导入</translation>
    </message>
    <message>
        <source>Import</source>
        <translation>导入</translation>
    </message>
    <message>
        <source>Cancel</source>
        <translation>取消</translation>
    </message>
    <message>
        <source>Import %1 certificates?</source>
        <translation>导入 %1 个证书？</translation>
    </message>
    <message>
        <source>Import certificate?</source>
        <translation>导入证书？</translation>
    </message>
    <message>
        <source>⚠ None of these certificates is issued for the sender&apos;s address (%1). Only import them if you are sure they really belong to this sender.</source>
        <translation>⚠ 这些证书没有一个是为发件人地址 (%1) 签发的。只有当你确信它们确实属于这位发件人时才导入。</translation>
    </message>
    <message>
        <source>✓ Issued for the sender&apos;s address (%1).</source>
        <translation>✓ 为发件人地址 (%1) 签发。</translation>
    </message>
    <message>
        <source>Root certificate authority</source>
        <translation>根证书颁发机构</translation>
    </message>
    <message>
        <source>Certificate authority</source>
        <translation>证书颁发机构</translation>
    </message>
    <message>
        <source>Certificate</source>
        <translation>证书</translation>
    </message>
    <message>
        <source>(no subject)</source>
        <translation>（无主题）</translation>
    </message>
    <message>
        <source>issued by: </source>
        <translation>颁发者: </translation>
    </message>
    <message>
        <source>EXPIRED on %1</source>
        <translation>已于 %1 过期</translation>
    </message>
    <message>
        <source>valid until %1</source>
        <translation>有效期至 %1</translation>
    </message>
    <message>
        <source>Already in your store — importing changes nothing.</source>
        <translation>已在你的存储中——导入不会有任何改变。</translation>
    </message>
    <message>
        <source>⚠ You already have a DIFFERENT certificate for this address: %1. Importing adds a second one; the newest usable certificate is used when encrypting.</source>
        <translation>⚠ 该地址你已有一个不同的证书：%1。导入会再添一个；加密时使用最新的可用证书。</translation>
    </message>
    <message>
        <source>Trust</source>
        <translation>信任</translation>
    </message>
    <message>
        <source>Trust this root certificate</source>
        <translation>信任此根证书</translation>
    </message>
    <message>
        <source>Signatures from every certificate this authority issues will count as valid, now and in future. Turn this on only for an authority you know — for example your own certificate, or your organisation&apos;s.</source>
        <translation>该机构签发的每一张证书，其签名今后都将被视为有效。只有对你了解的机构才开启此项——例如你自己的证书，或你所在组织的证书。</translation>
    </message>
    <message>
        <source>This root is already one of your trust anchors.</source>
        <translation>此根证书已经是你的信任锚之一。</translation>
    </message>
    <message>
        <source>Fetch missing issuer certificates</source>
        <translation>获取缺失的签发者证书</translation>
    </message>
    <message>
        <source>Downloads the issuing authorities named inside the certificate, over an encrypted connection. This tells that server that you received this mail. Nothing downloaded becomes trusted.</source>
        <translation>通过加密连接下载证书中所列的签发机构。这会让那台服务器知道你收到了这封邮件。下载到的内容不会因此获得信任。</translation>
    </message>
</context>
<context>
    <name>SmimeInfoPage</name>
    <message>
        <source>The sender (copy to self)</source>
        <translation>发件人（发给自己的副本）</translation>
    </message>
    <message>
        <source>⚠ Blind copy — this is you</source>
        <translation>⚠ 密送——这是你</translation>
    </message>
    <message>
        <source>⚠ Blind copy — in no header</source>
        <translation>⚠ 密送——不在任何信头中</translation>
    </message>
    <message>
        <source>A blind copy is hidden from the headers only. Every recipient certificate is named in the encrypted data itself, so anyone who receives this message can read this list too.</source>
        <translation>密送只是不出现在信头里。每个收件人证书都写在加密数据本身之中，因此收到这封邮件的人同样能读到这份名单。</translation>
    </message>
    <message>
        <source>Encryption info</source>
        <translation>加密信息</translation>
    </message>
    <message>
        <source>You (your certificate — decryptable)</source>
        <translation>你（你的证书——可以解密）</translation>
    </message>
    <message>
        <source>Recipient (cert not in your store)</source>
        <translation>收件人（证书不在你的存储中）</translation>
    </message>
    <message>
        <source>Other recipient</source>
        <translation>其他收件人</translation>
    </message>
    <message>
        <source>Copy all to clipboard</source>
        <translation>全部复制到剪贴板</translation>
    </message>
    <message>
        <source>Format</source>
        <translation>格式</translation>
    </message>
    <message>
        <source>No encryption</source>
        <translation>无加密</translation>
    </message>
    <message>
        <source>This message is not encrypted.</source>
        <translation>这封邮件没有加密。</translation>
    </message>
    <message>
        <source>Encrypted to %1 certificate(s)</source>
        <translation>已加密给 %1 张证书</translation>
    </message>
    <message>
        <source>(no subject)</source>
        <translation>（无主题）</translation>
    </message>
    <message>
        <source>Key usage: </source>
        <translation>密钥用途: </translation>
    </message>
    <message>
        <source>Signature certificate(s): %1</source>
        <translation>签名证书：%1</translation>
    </message>
    <message>
        <source>issued by: </source>
        <translation>颁发者: </translation>
    </message>
    <message>
        <source>Debug</source>
        <translation>调试</translation>
    </message>
    <message>
        <source>Hide debug info</source>
        <translation>隐藏调试信息</translation>
    </message>
    <message>
        <source>Show debug info</source>
        <translation>显示调试信息</translation>
    </message>
    <message>
        <source>Blind copy — named in no header of this message:</source>
        <translation>密送——本邮件的任何信头中都未提及：</translation>
    </message>
</context>
<context>
    <name>TemplatesPage</name>
    <message>
        <source>Templates</source>
        <translation>模板</translation>
    </message>
    <message>
        <source>Delete</source>
        <translation>删除</translation>
    </message>
    <message>
        <source>Deleting</source>
        <translation>正在删除</translation>
    </message>
    <message>
        <source>(no subject)</source>
        <translation>（无主题）</translation>
    </message>
    <message>
        <source>Encrypted + signed (%1)</source>
        <translation>已加密 + 已签名 (%1)</translation>
    </message>
    <message>
        <source>Encrypted (%1)</source>
        <translation>已加密 (%1)</translation>
    </message>
    <message>
        <source>Signed (%1)</source>
        <translation>已签名 (%1)</translation>
    </message>
    <message>
        <source>Not encrypted</source>
        <translation>未加密</translation>
    </message>
    <message>
        <source>No templates</source>
        <translation>没有模板</translation>
    </message>
    <message>
        <source>Save a message as a template from the composer</source>
        <translation>可在写信界面把一封邮件存为模板</translation>
    </message>
</context>
<context>
    <name>SearchPage</name>
    <message>
        <source>Inbox</source>
        <translation>收件箱</translation>
    </message>
    <message>
        <source>Outbox</source>
        <translation>发件箱</translation>
    </message>
    <message>
        <source>Sent</source>
        <translation>已发送</translation>
    </message>
    <message>
        <source>Drafts</source>
        <translation>草稿</translation>
    </message>
    <message>
        <source>Trash</source>
        <translation>废纸篓</translation>
    </message>
    <message>
        <source>Junk</source>
        <translation>垃圾邮件</translation>
    </message>
    <message>
        <source>Encrypted</source>
        <translation>已加密</translation>
    </message>
    <message>
        <source>Search</source>
        <translation>搜索</translation>
    </message>
    <message>
        <source>Sender, subject or text</source>
        <translation>发件人、主题或正文</translation>
    </message>
    <message>
        <source>Search on the server</source>
        <translation>在服务器上搜索</translation>
    </message>
    <message>
        <source>(no subject)</source>
        <translation>（无主题）</translation>
    </message>
    <message>
        <source>No matches.</source>
        <translation>没有匹配项。</translation>
    </message>
    <message>
        <source>Searching on the server…</source>
        <translation>正在服务器上搜索…</translation>
    </message>
    <message>
        <source>No connection — the server cannot be searched right now.</source>
        <translation>没有网络连接 — 目前无法搜索服务器。</translation>
    </message>
    <message>
        <source>The server search did not finish. Not every account type can search on the server.</source>
        <translation>服务器搜索未完成。并非所有账户类型都支持在服务器上搜索。</translation>
    </message>
    <message numerus="yes">
        <source>Server searched. %n more match(es) on the server were not loaded.</source>
        <translation>
            <numerusform>已搜索服务器。服务器上还有未加载的匹配项:%n 个</numerusform>
        </translation>
    </message>
    <message>
        <source>Server searched.</source>
        <translation>已搜索服务器。</translation>
    </message>
    <message>
        <source>The text of encrypted messages cannot be searched; they are found by sender and subject.</source>
        <translation>无法搜索加密邮件的正文;可通过发件人和主题找到它们。</translation>
    </message>
    <message>
        <source>Search this account</source>
        <translation>搜索此账户</translation>
    </message>
    <message>
        <source>Sender, subject and message text, in all folders</source>
        <translation>发件人、主题和邮件正文,所有文件夹</translation>
    </message>
    <message>
        <source>Extended search</source>
        <translation>高级搜索</translation>
    </message>
    <message>
        <source>Server searched. There are more matches on the server that were not loaded.</source>
        <translation>已搜索服务器。服务器上还有更多未加载的结果。</translation>
    </message>
    <message>
        <source>The text of encrypted messages cannot be searched. They are found by sender, and by subject unless the subject is encrypted too.</source>
        <translation>无法搜索加密邮件的正文。可以按发件人查找；如果主题未加密，也可以按主题查找。</translation>
    </message>
</context>
</TS>
