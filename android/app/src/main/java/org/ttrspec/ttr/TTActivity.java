package org.ttrspec.ttr;

import org.gt3revisited.gt3r.GT3Activity;

/** Tourist Trophy R-Spec's activity on the shared engine's SDL activity. */
public class TTActivity extends GT3Activity {
    @Override
    protected String joinLinkScheme() {
        return "ttr";
    }

    @Override
    protected Class<?> deviceTestActivity() {
        return TTDeviceTestActivity.class;
    }
}
