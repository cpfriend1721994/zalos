pragma ComponentBehavior: Bound
import Zalos

FileCardItem {
    id: card
    required property string msgId
    required property FileStateView uploadState
    required property string fileUrl

    signal viewerRequested()

    readonly property FileStateView fileState: ZaloClient.files.stateOf(card.fileUrl)

    uploading: card.uploadState !== null && card.uploadState.downloading
    downloading: card.fileState.downloading
    progress: card.uploadState !== null && card.uploadState.downloading ? card.uploadState.progress : card.fileState.progress
    saved: card.fileState.hasLocalPath
    onOpenRequested: ZaloClient.files.open(card.fileUrl, card.fileName, card.folderFiles >= 0)
    onRevealRequested: ZaloClient.files.reveal(card.fileState.path)
    onPlayRequested: {
        if (card.fileUrl !== "") card.viewerRequested();
    }
    onTransferRequested: {
        if (card.uploading) ZaloClient.files.cancelUpload(card.msgId);
        else if (card.downloading) ZaloClient.files.cancel(card.fileUrl);
        else ZaloClient.files.save(card.fileUrl, card.fileName, card.folderFiles >= 0);
    }
}
