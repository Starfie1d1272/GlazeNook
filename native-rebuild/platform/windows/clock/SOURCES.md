# Native clock typography

GlazeNook uses its own text layouts for the three legacy style identifiers.
It does not package the original Rainmeter layouts or unverified font files.
The original skin credits are retained in `ui/assets/sources`; DirectWrite
loads the separately licensed Quicksand and Allura fonts into a private collection.

The original native menus and editors are reused through the independent
`lume-widget-ui` library in `../widget_ui`. Their source attribution and GPL license
are retained in that directory rather than owned by the clock implementation.
