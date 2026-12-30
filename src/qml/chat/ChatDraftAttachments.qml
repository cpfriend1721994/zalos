pragma ComponentBehavior: Bound
import QtQuick
import Zalos

QtObject {
    id: drafts
    readonly property DraftAttachmentModel rows: DraftAttachmentModel {}
    readonly property int count: drafts.rows.count

    function urls(): list<string> {
        return drafts.rows.urls();
    }

    function putFile(fileUrlOrPath: string, replacedUrl: string): void {
        if (!fileUrlOrPath || fileUrlOrPath === "") return;
        drafts.rows.putRow(ZaloClient.fileInfoForUrl(fileUrlOrPath), replacedUrl);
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

    function park(convId: string): void {
        ZaloClient.parkDraftAttachments(convId, drafts.rows.takeRows());
    }

    function removeAt(index: int): void {
        drafts.rows.removeAt(index);
    }

    function clear(): void {
        drafts.rows.clear();
    }
}
