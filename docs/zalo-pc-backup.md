# Zalo PC backup interoperability

In Settings → Sync & backup, **Import data** accepts Zalos `.zbak` and Zalo PC V2
`.zl.zip` files. **Export for Zalo PC** writes a `.zl.zip` for the signed-in account.
Use the same account in both applications. Legacy Zalo PC V1 backups are outside
this feature. Import merges messages and skips IDs already in the local store.

`.zl.zip` uses the Zalo PC encryption format. Its CBC envelope has no authentication
tag. The importer validates structure and account layout, which cannot establish
authenticity. The standard Zalos `.zbak` uses a SHA-256 integrity check and is
unencrypted. Keep backups private and retain the original until recovery has been checked.

Zalos gets the PC key from the current online session for each operation. The
operation owns the key buffer and clears it after use. It never reads a saved key
file or writes the key to disk, program arguments, or logs.

The importer caps tar data and staged media separately at 32 GiB and checks the
manifest before writing entries. Archive member names are lookup keys for
generated staging filenames.
The PC database members are newline-delimited JSON and are read as such. Zalos
generates its own SQLite staging database and reads it on a separate read-only
connection. After validation it merges via fixed insert-only queries. Incoming
remote references use the shared URL policy.
Media and attachments use the regular Zalos download and open actions.

Video restoration and playback are separate checks. With Zalo PC 26.11.10 on
Linux, the imported sample recovered matching bytes but its offline player still
asked to retry. That playback case remains open.
