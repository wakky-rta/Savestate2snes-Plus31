# 変更履歴

## v0.5.2 · 2026-12-30

- セーブとロードの実行前確認を別々に選択できる「設定…」を追加しました。初期値は直接操作の F9 が毎回、F5 とダブルクリックはゲームごとの初回です。
- 確認の設定を既存の `Plus31.ini` に保存します。「Windows から直接操作」の状態も任意で次回に引き継げます。既定では手動で起動します。
- 非表示を選んでも転送・照合エラーや削除確認を表示します。設定保存に失敗したときは変更を取り消します。
- 通信処理とステート形式は v0.5.1 と共通です。既存データの変換は不要です。

## v0.5.1 · 2026-12-28

- PadSelect の `P2SLOT01` を確認して、2P 限定時に4番への切替と元の番号への復帰を自動化しました。旧版で識別値を確認できない場合は実機で4番を選択します。

## v0.5.0

- ゲーム名とカテゴリ別の既存フォルダーを参照できるようにしました。保存・ロードと番号変更・復帰でそれぞれ 1P または 2P を指定できます。

---

# English

## Changelog

### v0.5.2 · 2026-12-30

- Added independent save and load controls under 設定… (settings). The defaults prompt on every direct F9 save and on the first F5 or double-click load per game.
- Preferences use the existing `Plus31.ini`. Restoring the last Windows direct-control setting is optional. Manual mode remains the startup default.
- Transfer and verification errors and deletion prompts remain visible when confirmations are disabled. Failed settings writes roll back pending edits.
- Communication and the state format match v0.5.1. No migration is required.

### v0.5.1 · 2026-12-28

- Added automatic switching to slot 4 and back in 2P-only mode after verifying PadSelect's `P2SLOT01` signature. Select slot 4 on the console when using an older version without the signature.

### v0.5.0

- Restored access to existing game and category folders. Save/load and slot selection/return can independently use 1P or 2P.
