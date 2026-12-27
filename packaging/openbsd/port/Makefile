COMMENT =	plain-text editor for novels, stories and numbered crumbs
V =		0.10.0
DISTNAME =	prettywriter-${V}
CATEGORIES =	editors
HOMEPAGE =	https://github.com/AlfredoLlaquet/prettywriterapp
SITES =		${HOMEPAGE}/releases/download/v${V}/
EXTRACT_SUFX =	.tar.xz

# The project uses GPL-3.0-only. See NOTICE.md for the format specification, artwork, and word data.
PERMIT_PACKAGE = Yes
MODULES =	devel/cmake x11/qt6
MODQT6_DEPS =	No
LIB_DEPENDS =	archivers/libarchive devel/glib2 devel/kf6/syntax-highlighting textproc/hunspell x11/qt6/qtbase
RUN_DEPENDS =	print/poppler,-utils devel/desktop-file-utils x11/gtk+4,-guic
WANTLIB +=	${COMPILER_LIBCXX} KF6SyntaxHighlighting Qt6Core Qt6Gui Qt6Network Qt6Widgets Qt6Xml archive c
WANTLIB +=	gio-2.0 glib-2.0 gobject-2.0 hunspell-1.7 m
CONFIGURE_ARGS = -DBUILD_TESTING=OFF
NO_TEST =	Yes

post-install:
	${INSTALL_DATA_DIR} ${PREFIX}/share/prettywriter/dictionaries ${PREFIX}/share/prettywriter/thesaurus
	${INSTALL_DATA} ${WRKSRC}/word-data/dictionaries/* ${PREFIX}/share/prettywriter/dictionaries/
	${INSTALL_DATA} ${WRKSRC}/word-data/thesaurus/* ${PREFIX}/share/prettywriter/thesaurus/
.for component in MyThes SCOWL
	${INSTALL_DATA_DIR} ${PREFIX}/share/doc/prettywriter/third-party/${component}
	${INSTALL_DATA} ${WRKSRC}/word-data/third-party/${component}/* ${PREFIX}/share/doc/prettywriter/third-party/${component}/
.endfor

.include <bsd.port.mk>
