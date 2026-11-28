/*
 * Command & Conquer Generals Zero Hour(tm) - Flux Build (GeneralsX Android port)
 *
 * This program is free software: you can redistribute it and/or modify it under the terms of the
 * GNU General Public License as published by the Free Software Foundation, either version 3 of the
 * License, or (at your option) any later version.
 */
package com.generalsx.zerohour;

import android.app.Activity;
import android.content.ClipData;
import android.content.Intent;
import android.net.Uri;
import android.os.Bundle;

import java.util.ArrayList;
import java.util.List;

/**
 * GeneralsX @feature Flux Build 28/11/2026 v1.5 12217 Import from "Share" / "Open with" (owner): maps, replays and
 * ZIPs sent to Flux from another app. Draws nothing: it collects the shared files and hands them, with read access,
 * to SetupActivity (handleSharedImport), which runs the same import jobs as its buttons. Launcher only.
 */
public final class ImportShareActivity extends Activity {

    @Override
    protected void onCreate(Bundle savedInstanceState) {
        super.onCreate(savedInstanceState);
        List<Uri> uris = new ArrayList<>();
        Intent in = getIntent();
        try {
            collect(in, uris);
        } catch (RuntimeException e) {
            uris.clear(); // a malformed share (an extra that is not a Uri): nothing to import
        }
        if (!uris.isEmpty()) {
            ClipData clip = ClipData.newRawUri("files", uris.get(0));
            for (int i = 1; i < uris.size(); i++) clip.addItem(new ClipData.Item(uris.get(i)));
            Intent out = new Intent(this, SetupActivity.class);
            out.setAction(SetupActivity.ACTION_IMPORT_SHARED);
            out.setClipData(clip);
            out.addFlags(Intent.FLAG_GRANT_READ_URI_PERMISSION);
            startActivity(out);
        }
        finish();
    }

    /** Content URIs from another app only: never file://, never Flux's own FileProvider. */
    static boolean acceptable(android.content.Context ctx, Uri u) {
        return u != null && "content".equals(u.getScheme())
            && !(ctx.getPackageName() + ".fileprovider").equals(u.getAuthority());
    }

    private void collect(Intent in, List<Uri> uris) {
        if (in != null) {
            String action = in.getAction();
            if (Intent.ACTION_SEND.equals(action)) {
                Uri u = in.getParcelableExtra(Intent.EXTRA_STREAM);
                if (acceptable(this, u)) uris.add(u);
            } else if (Intent.ACTION_SEND_MULTIPLE.equals(action)) {
                ArrayList<Uri> list = in.getParcelableArrayListExtra(Intent.EXTRA_STREAM);
                if (list != null) {
                    for (Uri u : list) if (acceptable(this, u)) uris.add(u);
                }
            } else if (Intent.ACTION_VIEW.equals(action) && acceptable(this, in.getData())) {
                uris.add(in.getData());
            }
        }
    }
}
