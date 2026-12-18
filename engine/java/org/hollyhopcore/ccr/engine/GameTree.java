package org.hollyhopcore.ccr.engine;

import android.content.ContentResolver;
import android.database.Cursor;
import android.net.Uri;
import android.provider.DocumentsContract;
import android.provider.DocumentsContract.Document;
import java.io.*;
import java.util.*;

final class GameTree implements GameData.Source {
    private final ContentResolver resolver;
    private final Uri tree;
    private final Map<String, Uri> files = new HashMap<>();

    GameTree(ContentResolver resolver, Uri tree) throws IOException {
        this.resolver = resolver;
        this.tree = tree;
        if (!"content".equals(tree.getScheme()) || !DocumentsContract.isTreeUri(tree))
            throw new IOException(GameData.tr("Choose the game folder.", "Vyber složku s hrou."));
        String data = scan(DocumentsContract.getTreeDocumentId(tree), "");
        if (data == null) throw new IOException(GameData.tr("Choose the parent folder containing Data and both TTF fonts.", "Vyber nadřazenou složku hry obsahující Data a oba fonty TTF."));
        scan(data, "Data/");
        for (GameData.Entry e : SteamFiles.FILES)
            if (!files.containsKey(e.path)) throw new IOException(GameData.tr("Missing file – ", "Chybí soubor ") + e.path);
    }

    private String scan(String id, String prefix) throws IOException {
        Uri children = DocumentsContract.buildChildDocumentsUriUsingTree(tree, id);
        String[] fields = {Document.COLUMN_DOCUMENT_ID, Document.COLUMN_DISPLAY_NAME,
                           Document.COLUMN_MIME_TYPE, Document.COLUMN_SIZE};
        String data = null;
        try (Cursor c = resolver.query(children, fields, null, null, null)) {
            if (c == null) throw new IOException(GameData.tr("Cannot open the folder.", "Složku nelze otevřít."));
            while (c.moveToNext()) {
                String name = c.getString(1);
                if (name == null || name.contains("/") || name.contains("\\")) continue;
                if (Document.MIME_TYPE_DIR.equals(c.getString(2))) {
                    if (prefix.isEmpty() && name.equalsIgnoreCase("Data")) {
                        if (data != null) throw new IOException(GameData.tr("Found two Data folders.", "Nalezeny dvě složky Data."));
                        data = c.getString(0);
                    }
                    continue;
                }
                for (GameData.Entry e : SteamFiles.FILES) {
                    if (!e.path.equalsIgnoreCase(prefix + name)) continue;
                    if (!c.isNull(3) && c.getLong(3) >= 0 && c.getLong(3) != e.size)
                        throw new IOException(GameData.tr("Unexpected size for ", "Jiná velikost souboru ") + e.path);
                    Uri file = DocumentsContract.buildDocumentUriUsingTree(tree, c.getString(0));
                    if (files.put(e.path, file) != null) throw new IOException(GameData.tr("Duplicate file – ", "Duplicitní soubor ") + e.path);
                }
            }
        }
        return data;
    }

    @Override public InputStream open(String path) throws IOException {
        InputStream input = resolver.openInputStream(files.get(path));
        if (input == null) throw new IOException(GameData.tr("Cannot read ", "Nelze číst ") + path);
        return input;
    }
}
