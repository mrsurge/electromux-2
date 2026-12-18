// Copyright (c) 2026 Electromux contributors.
// Use of this source code is governed by the MIT license in Electron's root LICENSE file.
package org.electromux.host;

import android.app.AlertDialog;
import android.content.Context;
import android.view.Gravity;
import android.view.Window;

/** Native presentation only. The caller owns lifecycle and result handling. */
final class NativeDialogPresenter {
    private static final class Completion {
        private final Runnable mAccept;
        private final Runnable mCancel;
        private boolean mFinished;

        Completion(Runnable accept, Runnable cancel) {
            mAccept = accept;
            mCancel = cancel;
        }

        void finish(boolean accepted) {
            if (mFinished) return;
            mFinished = true;
            if (accepted) mAccept.run();
            else mCancel.run();
        }
    }

    static AlertDialog show(Context context, PresentationHints hints,
            Runnable accept, Runnable cancel) {
        Completion completion = new Completion(accept, cancel);
        AlertDialog dialog = new AlertDialog.Builder(context)
                .setTitle("Native dialog")
                .setMessage("Android presentation: " + hints.role + "\n"
                        + hints.placement + " · " + hints.animation)
                .setPositiveButton("OK", (ignored, which) -> completion.finish(true))
                .setNegativeButton("Cancel", (ignored, which) -> completion.finish(false))
                .create();
        dialog.setOnDismissListener(ignored -> completion.finish(false));
        Window window = dialog.getWindow();
        if (window != null) {
            String placement = hints.placement;
            int horizontal = placement.endsWith("left") ? Gravity.LEFT
                    : placement.endsWith("right") ? Gravity.RIGHT : Gravity.CENTER_HORIZONTAL;
            int vertical = placement.startsWith("top") ? Gravity.TOP
                    : placement.startsWith("bottom") ? Gravity.BOTTOM : Gravity.CENTER_VERTICAL;
            window.setGravity(horizontal | vertical);
            PresentationHints.applyAnimation(window, hints.animation, PresentationHints.defaultExit(hints.animation));
        }
        dialog.show();
        SystemBarAppearance.apply(dialog.getWindow());
        return dialog;
    }
}
