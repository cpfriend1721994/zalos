pragma ComponentBehavior: Bound
import QtQuick
import Zalos

QtObject {
    id: drafts
    readonly property DraftAttachmentModel rows: DraftAttachmentModel {}
    readonly property int count: drafts.rows.count

    function addFile(fileUrlOrPath: string): void {
        if (!fileUrlOrPath || fileUrlOrPath === "") return;
        drafts.rows.addRow(ZaloClient.fileInfoForUrl(fileUrlOrPath));
    }

    function addFiles(fileUrls: var): void {
        drafts.rows.addRows(ZaloClient.fileInfosForUrls(fileUrls));
    }

    function addRows(incoming: var): void {
        if (!incoming) return;
        drafts.rows.addRows(incoming);
    }

    function drainPending(): void {
        drafts.rows.addRows(ZaloClient.takePendingDraftAttachments());
    }

    function removeAt(index: int): void {
        drafts.rows.removeAt(index);
    }

    function clear(): void {
        drafts.rows.clear();
    }
}
