# Neo Nexus Engine (Decoupled KHTML on Qt 6, zero KF5)

set(KHTML_SRC "${CMAKE_CURRENT_SOURCE_DIR}/src")
set(KHTML_BIN "${CMAKE_CURRENT_BINARY_DIR}/engine")
file(MAKE_DIRECTORY "${KHTML_BIN}")
file(MAKE_DIRECTORY "${KHTML_BIN}/css")

include(CheckIncludeFiles)
include(CheckFunctionExists)

set(SVG_SUPPORT 1)
set(HAVE_X11 0)
set(HAVE_KGLOBALACCEL 0)
set(KSSL_HAVE_SSL 0)
set(KDELIBSUFF "")

check_include_files(malloc.h HAVE_MALLOC_H)
check_include_files(alloca.h HAVE_ALLOCA_H)
check_function_exists(getpagesize HAVE_GETPAGESIZE)
check_function_exists(mmap HAVE_MMAP)

configure_file("${KHTML_SRC}/config-khtml.h.cmake" "${KHTML_BIN}/config-khtml.h")
configure_file("${KHTML_SRC}/html/ksslconfig.h.cmake" "${KHTML_BIN}/ksslconfig.h")

file(WRITE "${KHTML_BIN}/khtml_version.h"
"#ifndef KHTML_VERSION_H\n#define KHTML_VERSION_H\n#define KHTML_VERSION_STRING \"0.1.0-neonexus\"\n#define KHTML_VERSION_MAJOR 0\n#define KHTML_VERSION_MINOR 1\n#define KHTML_VERSION_PATCH 0\n#endif\n")

# Gperf generated tables
add_custom_command(
    OUTPUT "${KHTML_BIN}/doctypes.h"
    COMMAND ${GPERF_EXECUTABLE} --key-positions=* "${KHTML_SRC}/html/doctypes.gperf" > "${KHTML_BIN}/doctypes.h"
    DEPENDS "${KHTML_SRC}/html/doctypes.gperf"
)
add_custom_command(
    OUTPUT "${KHTML_BIN}/kentities-gperf.h"
    COMMAND ${GPERF_EXECUTABLE} --key-positions=* -D -s 2 "${KHTML_SRC}/html/kentities.gperf" > "${KHTML_BIN}/kentities-gperf.h"
    DEPENDS "${KHTML_SRC}/html/kentities.gperf"
)

# KJS lookup tables for ECMA bindings
set(NEONEXUS_ECMA_LUTS "")
macro(neonexus_ecma_lut _in_file _out_file)
    set(_out_path "${KHTML_BIN}/${_out_file}")
    add_custom_command(
        OUTPUT "${_out_path}"
        COMMAND ${PERL_EXECUTABLE} "${KJS_CREATE_HASH_TABLE}" "${KHTML_SRC}/${_in_file}" > "${_out_path}"
        DEPENDS "${KHTML_SRC}/${_in_file}"
    )
    list(APPEND NEONEXUS_ECMA_LUTS "${_out_path}")
endmacro()

neonexus_ecma_lut(ecma/kjs_dom.cpp             kjs_dom.lut.h)
neonexus_ecma_lut(ecma/kjs_html.cpp            kjs_html.lut.h)
neonexus_ecma_lut(ecma/kjs_window.cpp          kjs_window.lut.h)
neonexus_ecma_lut(ecma/kjs_css.cpp             kjs_css.lut.h)
neonexus_ecma_lut(ecma/kjs_events.cpp          kjs_events.lut.h)
neonexus_ecma_lut(ecma/kjs_navigator.cpp       kjs_navigator.lut.h)
neonexus_ecma_lut(ecma/kjs_mozilla.cpp         kjs_mozilla.lut.h)
neonexus_ecma_lut(ecma/kjs_range.cpp           kjs_range.lut.h)
neonexus_ecma_lut(ecma/kjs_traversal.cpp       kjs_traversal.lut.h)
neonexus_ecma_lut(ecma/kjs_views.cpp           kjs_views.lut.h)
neonexus_ecma_lut(ecma/xmlhttprequest.cpp      xmlhttprequest.lut.h)
neonexus_ecma_lut(ecma/xmlserializer.cpp       xmlserializer.lut.h)
neonexus_ecma_lut(ecma/domparser.cpp           domparser.lut.h)
neonexus_ecma_lut(ecma/kjs_context2d.cpp       kjs_context2d.lut.h)
neonexus_ecma_lut(ecma/kjs_xpath.cpp           kjs_xpath.lut.h)
neonexus_ecma_lut(ecma/kjs_arraybuffer.cpp     kjs_arraybuffer.lut.h)
neonexus_ecma_lut(ecma/kjs_arraybufferview.cpp kjs_arraybufferview.lut.h)
neonexus_ecma_lut(ecma/kjs_clientrect.cpp      kjs_clientrect.lut.h)

# Generate IDL JS bindings for HTML5 media elements
set(NEONEXUS_IDL_SRCS "")
get_target_property(QT6_MOC_EXECUTABLE Qt6::moc IMPORTED_LOCATION)
macro(neonexus_js_binding _in_file)
    get_filename_component(_name "${_in_file}" NAME_WE)
    set(_out_h "${KHTML_BIN}/JS${_name}.h")
    set(_out_cpp "${KHTML_BIN}/JS${_name}.cpp")
    set(_scripts "${KHTML_SRC}/bindings/scripts")
    add_custom_command(
        OUTPUT "${_out_h}" "${_out_cpp}"
        COMMAND ${PERL_EXECUTABLE} "-I${_scripts}"
                "${_scripts}/generate-bindings.pl"
                --include=html
                --generator=JS
                "--outputdir=${KHTML_BIN}"
                "--preprocessor=${QT6_MOC_EXECUTABLE} -E"
                --defines=ENABLE_VIDEO
                "${KHTML_SRC}/${_in_file}"
        DEPENDS "${KHTML_SRC}/${_in_file}" "${_scripts}/CodeGeneratorJS.pm"
    )
    set_source_files_properties("${_out_h}" "${_out_cpp}" PROPERTIES SKIP_AUTOMOC TRUE)
    list(APPEND NEONEXUS_IDL_SRCS "${_out_h}" "${_out_cpp}")
endmacro()

neonexus_js_binding(html/TimeRanges.idl)
neonexus_js_binding(html/MediaError.idl)
neonexus_js_binding(html/HTMLMediaElement.idl)
neonexus_js_binding(html/HTMLAudioElement.idl)
neonexus_js_binding(html/HTMLVideoElement.idl)

set_source_files_properties(
    "${KHTML_BIN}/doctypes.h"
    "${KHTML_BIN}/kentities-gperf.h"
    ${NEONEXUS_ECMA_LUTS}
    PROPERTIES SKIP_AUTOMOC TRUE
)

# Compat implementation sources (pure Qt 6 replacements for KF5)
set(NEONEXUS_COMPAT_SRCS
    neonexus/compat/kio_qt6.cpp
    neonexus/extensions/ExtensionManager.cpp
    neonexus/compat/khtml_debug.cpp
    neonexus/compat/neonexus_stubs.cpp
    neonexus/js/NexusJSRuntime.cpp
    neonexus/js/NexusJSRuntime.h
    src/html/ksslkeygen.h
    neonexus/compat/kjob.h
    neonexus/compat/kio/jobclasses.h
    neonexus/compat/kparts/part.h
    neonexus/compat/kparts/readonlypart.h
    neonexus/compat/kparts/browserextension.h
    neonexus/compat/kparts/browserhostextension.h
    neonexus/compat/kparts/htmlextension.h
    neonexus/compat/kparts/scriptableextension.h
    neonexus/compat/kparts/liveconnectextension.h
    neonexus/compat/kparts/partmanager.h
    neonexus/compat/kparts/statusbarextension.h
    neonexus/compat/kparts/textextension.h
    neonexus/compat/kparts/browserinterface.h
    neonexus/compat/kparts/browserrun.h
    neonexus/compat/kparts/historyprovider.h
    neonexus/compat/kactioncollection.h
    neonexus/compat/kxmlguifactory.h
    neonexus/compat/kwallet.h
    neonexus/compat/kfind.h
    neonexus/compat/kfinddialog.h
    neonexus/compat/ktoggleaction.h
    neonexus/compat/kcompressiondevice.h
    neonexus/compat/kmisc.h
    neonexus/compat/ktextedit.h
    neonexus/compat/klineedit.h
    neonexus/compat/kbookmarkmanager.h
    neonexus/compat/kbookmarkdialog.h
    neonexus/compat/kcodecaction.h
    neonexus/compat/knotification.h
    neonexus/compat/kcompletionbox.h
    neonexus/compat/kpassivepopup.h
    neonexus/compat/kreplace.h
    neonexus/compat/sonnet/dialog.h
    neonexus/compat/phonon/mediaobject.h
)

# Generate Qt UI headers via Qt6::uic
qt_wrap_ui(NEONEXUS_UI_HEADERS
    src/ui/findbar/khtmlfindbar_base.ui
    src/ui/passwordbar/storepassbar_base.ui
    src/htmlpageinfo.ui
    src/kjserrordlgbase.ui
)

set(NEONEXUS_UI_SRCS
    ${NEONEXUS_UI_HEADERS}
    src/ui/findbar/khtmlfind.cpp
    src/ui/findbar/khtmlfindbar.cpp
    src/ui/passwordbar/storepassbar.cpp
)

# Core KHTML sources
set(NEONEXUS_GRAPHICS_SRCS
    src/platform/graphics/AffineTransform.cpp
    src/platform/graphics/FloatPoint.cpp
    src/platform/graphics/FloatRect.cpp
    src/platform/graphics/FloatSize.cpp
    src/platform/graphics/IntRect.cpp
    src/platform/graphics/Path.cpp
    src/platform/graphics/GraphicsTypes.cpp
    src/platform/graphics/PathTraversalState.cpp
    src/platform/graphics/qt/AffineTransformQt.cpp
    src/platform/graphics/qt/FloatPointQt.cpp
    src/platform/graphics/qt/FloatRectQt.cpp
    src/platform/graphics/qt/IntPointQt.cpp
    src/platform/graphics/qt/IntRectQt.cpp
    src/platform/graphics/qt/IntSizeQt.cpp
    src/platform/graphics/qt/PathQt.cpp
)

set(NEONEXUS_DOM_SRCS
    src/dom/dom_misc.cpp
    src/dom/html_block.cpp
    src/dom/html_inline.cpp
    src/dom/css_rule.cpp
    src/dom/dom_node.cpp
    src/dom/html_document.cpp
    src/dom/html_list.cpp
    src/dom/css_stylesheet.cpp
    src/dom/dom_string.cpp
    src/dom/html_element.cpp
    src/dom/html_misc.cpp
    src/dom/css_value.cpp
    src/dom/dom_text.cpp
    src/dom/html_object.cpp
    src/dom/dom_doc.cpp
    src/dom/dom_xml.cpp
    src/dom/html_head.cpp
    src/dom/dom_element.cpp
    src/dom/html_base.cpp
    src/dom/html_image.cpp
    src/dom/html_form.cpp
    src/dom/dom2_range.cpp
    src/dom/html_table.cpp
    src/dom/dom2_traversal.cpp
    src/dom/dom2_events.cpp
    src/dom/dom2_views.cpp
    src/dom/QualifiedName.cpp
    src/dom/dom3_xpath.cpp
)

set(NEONEXUS_XPATH_SRCS
    src/xpath/expression.cpp
    src/xpath/functions.cpp
    src/xpath/parsedstatement.cpp
    src/xpath/path.cpp
    src/xpath/predicate.cpp
    src/xpath/step.cpp
    src/xpath/tokenizer.cpp
    src/xpath/parser.cpp
    src/xpath/util.cpp
    src/xpath/variablereference.cpp
)

set(NEONEXUS_IMLOAD_SRCS
    src/imload/imageplane.cpp
    src/imload/rawimageplane.cpp
    src/imload/scaledimageplane.cpp
    src/imload/pixmapplane.cpp
    src/imload/animprovider.cpp
    src/imload/imagepainter.cpp
    src/imload/updater.cpp
    src/imload/image.cpp
    src/imload/imagemanager.cpp
    src/imload/animtimer.cpp
    src/imload/canvasimage.cpp
    src/imload/decoders/jpegloader.cpp
    src/imload/decoders/pngloader.cpp
    src/imload/decoders/gifloader.cpp
    src/imload/decoders/qimageioloader.cpp
)

set(NEONEXUS_CSS_SRCS
    src/css/css_stylesheetimpl.cpp
    src/css/css_ruleimpl.cpp
    src/css/css_valueimpl.cpp
    src/css/css_svgvalueimpl.cpp
    src/css/css_base.cpp
    src/css/cssparser.cpp
    src/css/cssstyleselector.cpp
    src/css/csshelper.cpp
    src/css/parser.cpp
    src/css/css_renderstyledeclarationimpl.cpp
    src/css/css_mediaquery.cpp
    src/css/css_calc.cpp
    src/css/css_compat_translator.cpp
    src/css/css_modern_values.cpp
    src/css/css_svgcssparser.cpp
    src/css/SVGCSSStyleSelector.cpp
    src/css/css_webfont.cpp
)

set(NEONEXUS_XML_SRCS
    src/xml/security_origin.cpp
    src/xml/dom_docimpl.cpp
    src/xml/dom_nodeimpl.cpp
    src/xml/dom_nodelistimpl.cpp
    src/xml/dom_textimpl.cpp
    src/xml/dom_elementimpl.cpp
    src/xml/dom_stringimpl.cpp
    src/xml/dom2_rangeimpl.cpp
    src/xml/dom2_traversalimpl.cpp
    src/xml/xml_tokenizer.cpp
    src/xml/dom_xmlimpl.cpp
    src/xml/dom2_eventsimpl.cpp
    src/xml/dom2_viewsimpl.cpp
    src/xml/dom_restyler.cpp
    src/xml/ClassNames.cpp
    src/xml/dom_position.cpp
    src/xml/dom_positioniterator.cpp
    src/xml/dom_selection.cpp
    src/xml/wa_selectors.cpp
    src/xml/dom3_xpathimpl.cpp
)

set(NEONEXUS_HTML_SRCS
    src/html/htmlparser.cpp
    src/html/htmltokenizer.cpp
    src/html/htmlprospectivetokenizer.cpp
    src/html/dtd.cpp
    src/html/html_headimpl.cpp
    src/html/html_blockimpl.cpp
    src/html/html_elementimpl.cpp
    src/html/html_inlineimpl.cpp
    src/html/html_documentimpl.cpp
    src/html/html_baseimpl.cpp
    src/html/html_imageimpl.cpp
    src/html/html_listimpl.cpp
    src/html/html_miscimpl.cpp
    src/html/html_formimpl.cpp
    src/html/html_objectimpl.cpp
    src/html/html_tableimpl.cpp
    src/html/html_canvasimpl.cpp
    src/html/HTMLMediaElement.cpp
    src/html/HTMLAudioElement.cpp
    src/html/HTMLVideoElement.cpp
    src/html/HTMLSourceElement.cpp
    src/html/TimeRanges.cpp
    src/html/kentities.cpp
)

set(NEONEXUS_SVG_SRCS
    src/svg/SVGDocument.cpp
    src/svg/SVGSVGElement.cpp
    src/svg/SVGStyledLocatableElement.cpp
    src/svg/SVGLocatable.cpp
    src/svg/SVGStyledElement.cpp
    src/svg/SVGStylable.cpp
    src/svg/SVGElement.cpp
    src/svg/SVGLength.cpp
    src/svg/SVGTransformable.cpp
    src/svg/SVGTransform.cpp
    src/svg/SVGAngle.cpp
    src/svg/SVGDocumentExtensions.cpp
    src/svg/SVGParserUtilities.cpp
    src/svg/SVGTransformDistance.cpp
    src/svg/SVGTransformList.cpp
    src/svg/SVGStringList.cpp
    src/svg/SVGStyledTransformableElement.cpp
    src/svg/SVGTests.cpp
    src/svg/SVGLangSpace.cpp
    src/svg/SVGExternalResourcesRequired.cpp
    src/svg/SVGRectElement.cpp
    src/svg/SVGPreserveAspectRatio.cpp
    src/svg/SVGFitToViewBox.cpp
    src/svg/SVGCircleElement.cpp
    src/svg/SVGStyleElement.cpp
    src/svg/SVGEllipseElement.cpp
    src/svg/SVGPointList.cpp
    src/svg/SVGAnimatedPoints.cpp
    src/svg/SVGPolyElement.cpp
    src/svg/SVGPolygonElement.cpp
    src/svg/SVGPolylineElement.cpp
    src/svg/SVGAnimatedPathData.cpp
    src/svg/SVGPathSegArc.cpp
    src/svg/SVGPathSegClosePath.cpp
    src/svg/SVGPathSegCurvetoCubic.cpp
    src/svg/SVGPathSegCurvetoCubicSmooth.cpp
    src/svg/SVGPathSegCurvetoQuadratic.cpp
    src/svg/SVGPathSegCurvetoQuadraticSmooth.cpp
    src/svg/SVGPathSegLineto.cpp
    src/svg/SVGPathSegLinetoHorizontal.cpp
    src/svg/SVGPathSegLinetoVertical.cpp
    src/svg/SVGPathSegList.cpp
    src/svg/SVGPathSegMoveto.cpp
    src/svg/SVGPathElement.cpp
    src/svg/SVGURIReference.cpp
    src/svg/SVGStopElement.cpp
    src/svg/SVGGradientElement.cpp
    src/svg/SVGLinearGradientElement.cpp
    src/svg/SVGRadialGradientElement.cpp
    src/svg/SVGDefsElement.cpp
    src/svg/SVGClipPathElement.cpp
    src/svg/SVGGElement.cpp
    src/svg/SVGElementInstance.cpp
    src/svg/SVGElementInstanceList.cpp
    src/svg/SVGUseElement.cpp
    src/svg/SVGLineElement.cpp
    src/svg/SVGTextPathElement.cpp
    src/svg/SVGTextContentElement.cpp
    src/svg/SVGNumberList.cpp
    src/svg/SVGTextPositioningElement.cpp
    src/svg/SVGLengthList.cpp
    src/svg/SVGTextElement.cpp
    src/svg/SVGAElement.cpp
    src/svg/SVGScriptElement.cpp
    src/svg/SVGTitleElement.cpp
    src/svg/SVGDescElement.cpp
    src/svg/SVGNames.cpp
    src/svg/SVGZoomAndPan.cpp
    src/svg/SVGViewSpec.cpp
    src/svg/SVGTSpanElement.cpp
    src/svg/SVGGlyphElement.cpp
    src/svg/SVGAltGlyphElement.cpp
    src/svg/SVGHKernElement.cpp
    src/svg/SVGMissingGlyphElement.cpp
    src/svg/SVGFontElement.cpp
    src/svg/SVGFontData.cpp
    src/svg/graphics/SVGResource.cpp
    src/svg/graphics/SVGPaintServer.cpp
    src/svg/graphics/qt/SVGPaintServerQt.cpp
    src/svg/graphics/SVGPaintServerSolid.cpp
    src/svg/graphics/qt/SVGPaintServerSolidQt.cpp
    src/svg/graphics/SVGResourceClipper.cpp
    src/svg/graphics/qt/SVGResourceClipperQt.cpp
    src/svg/graphics/SVGPaintServerGradient.cpp
    src/svg/graphics/SVGPaintServerLinearGradient.cpp
    src/svg/graphics/SVGPaintServerRadialGradient.cpp
    src/svg/graphics/qt/SVGPaintServerGradientQt.cpp
    src/svg/graphics/qt/SVGPaintServerLinearGradientQt.cpp
    src/svg/graphics/qt/SVGPaintServerRadialGradientQt.cpp
    src/rendering/RenderSVGRoot.cpp
    src/rendering/RenderPath.cpp
    src/rendering/SVGRenderStyleDefs.cpp
    src/rendering/SVGRenderStyle.cpp
    src/rendering/RenderSVGGradientStop.cpp
    src/rendering/RenderSVGContainer.cpp
    src/rendering/SVGRenderSupport.cpp
    src/rendering/RenderSVGHiddenContainer.cpp
    src/rendering/RenderSVGTransformableContainer.cpp
    src/rendering/SVGInlineFlowBox.cpp
    src/rendering/SVGRootInlineBox.cpp
    src/rendering/RenderSVGTextPath.cpp
    src/rendering/SVGInlineTextBox.cpp
    src/rendering/SVGCharacterLayoutInfo.cpp
    src/rendering/RenderSVGInline.cpp
    src/rendering/RenderSVGText.cpp
    src/rendering/RenderSVGBlock.cpp
    src/rendering/RenderSVGInlineText.cpp
    src/rendering/RenderSVGTSpan.cpp
)

set(NEONEXUS_RENDER_SRCS
    src/rendering/bidi.cpp
    src/rendering/break_lines.cpp
    src/rendering/render_block.cpp
    src/rendering/render_flex.cpp
    src/rendering/render_grid.cpp
    src/rendering/render_inline.cpp
    src/rendering/render_style.cpp
    src/rendering/render_object.cpp
    src/rendering/render_container.cpp
    src/rendering/render_box.cpp
    src/rendering/render_flow.cpp
    src/rendering/render_text.cpp
    src/rendering/render_arena.cpp
    src/rendering/render_layer.cpp
    src/rendering/render_image.cpp
    src/rendering/render_table.cpp
    src/rendering/table_layout.cpp
    src/rendering/render_replaced.cpp
    src/rendering/render_form.cpp
    src/rendering/render_list.cpp
    src/rendering/render_canvas.cpp
    src/rendering/render_frames.cpp
    src/rendering/render_br.cpp
    src/rendering/render_body.cpp
    src/rendering/font.cpp
    src/rendering/render_line.cpp
    src/rendering/render_generated.cpp
    src/rendering/enumerate.cpp
    src/rendering/counter_tree.cpp
    src/rendering/render_canvasimage.cpp
    src/rendering/render_position.cpp
    src/rendering/render_media.cpp
    src/rendering/media_controls.cpp
)

set(NEONEXUS_MISC_SRCS
    src/misc/loader.cpp
    src/misc/helper.cpp
    src/misc/arena.cpp
    src/misc/stringit.cpp
    src/misc/paintbuffer.cpp
    src/misc/imagefilter.cpp
    src/misc/borderarcstroker.cpp
    src/misc/idstring.cpp
    src/misc/htmlnames.cpp
    src/misc/AtomicString.cpp
    src/misc/woff.cpp
    src/misc/guess_ja.cpp
    src/misc/kencodingdetector.cpp
)

set(NEONEXUS_EDITING_SRCS
    src/editing/jsediting.cpp
    src/editing/editing.cpp
    src/editing/editor.cpp
    src/editing/htmlediting_impl.cpp
)

set(NEONEXUS_ECMA_SRCS
    src/ecma/kjs_binding.cpp
    src/ecma/kjs_dom.cpp
    src/ecma/kjs_html.cpp
    src/ecma/kjs_window.cpp
    src/ecma/kjs_navigator.cpp
    src/ecma/kjs_proxy.cpp
    src/ecma/kjs_css.cpp
    src/ecma/kjs_range.cpp
    src/ecma/kjs_traversal.cpp
    src/ecma/kjs_events.cpp
    src/ecma/kjs_views.cpp
    src/ecma/kjs_mozilla.cpp
    src/ecma/JSHTMLElement.cpp
    src/ecma/xmlhttprequest.cpp
    src/ecma/xmlserializer.cpp
    src/ecma/domparser.cpp
    src/ecma/kjs_context2d.cpp
    src/ecma/kjs_audio.cpp
    src/ecma/kjs_xpath.cpp
    src/ecma/kjs_scriptable.cpp
    src/ecma/kjs_data.cpp
    src/ecma/kjs_arraybuffer.cpp
    src/ecma/kjs_arraybufferview.cpp
    src/ecma/kjs_arraytyped.cpp
    src/ecma/kjs_clientrect.cpp
)

set(NEONEXUS_SHELL_ENGINE_SRCS
    src/khtmlview.cpp
    src/khtmlviewbar.cpp
    src/khtmlviewbarwidget.cpp
    src/khtml_part.cpp
    src/khtml_childframe.cpp
    src/khtml_run.cpp
    src/khtml_global.cpp
    src/khtml_settings.cpp
    src/khtml_filter.cpp
    src/khtml_events.cpp
    src/khtml_ext.cpp
    src/khtml_pagecache.cpp
    src/khtml_printsettings.cpp
    src/khtml_iface.cpp
    src/kjserrordlg.cpp
)

add_library(neonexus_engine STATIC
    neonexus/resources.qrc
    src/khtml.qrc
    "${KHTML_BIN}/doctypes.h"
    "${KHTML_BIN}/kentities-gperf.h"
    ${NEONEXUS_ECMA_LUTS}
    ${NEONEXUS_IDL_SRCS}
    ${NEONEXUS_COMPAT_SRCS}
    ${NEONEXUS_UI_SRCS}
    ${NEONEXUS_GRAPHICS_SRCS}
    ${NEONEXUS_DOM_SRCS}
    ${NEONEXUS_XPATH_SRCS}
    ${NEONEXUS_IMLOAD_SRCS}
    ${NEONEXUS_CSS_SRCS}
    ${NEONEXUS_XML_SRCS}
    ${NEONEXUS_HTML_SRCS}
    ${NEONEXUS_SVG_SRCS}
    ${NEONEXUS_RENDER_SRCS}
    ${NEONEXUS_MISC_SRCS}
    ${NEONEXUS_EDITING_SRCS}
    ${NEONEXUS_ECMA_SRCS}
    ${NEONEXUS_SHELL_ENGINE_SRCS}
)

set_target_properties(neonexus_engine PROPERTIES
    AUTOMOC ON
    AUTORCC ON
)

target_compile_definitions(neonexus_engine
    PUBLIC
        ENABLE_SVG=1
        ENABLE_SVG_FONTS=1
        ENABLE_VIDEO=1
        WTF_PLATFORM_QT=1
        QT_NO_SIGNALS_SLOTS_KEYWORDS
)

target_include_directories(neonexus_engine
    PUBLIC
        "${CMAKE_CURRENT_SOURCE_DIR}/neonexus/compat"
        "${CMAKE_CURRENT_SOURCE_DIR}/neonexus/js"
        "${CMAKE_CURRENT_SOURCE_DIR}/neonexus/extensions"
        "${CMAKE_CURRENT_BINARY_DIR}"
        "${KHTML_BIN}"
        "${KHTML_SRC}"
        "${KHTML_SRC}/misc"
        "${KHTML_SRC}/dom"
        "${KHTML_SRC}/xml"
        "${KHTML_SRC}/html"
        "${KHTML_SRC}/rendering"
        "${KHTML_SRC}/ecma"
        "${KHTML_SRC}/imload"
        "${KHTML_SRC}/imload/decoders"
        "${KHTML_SRC}/svg"
        "${KHTML_SRC}/svg/graphics"
        "${KHTML_SRC}/platform/graphics"
        "${KHTML_SRC}/platform/text"
        "${KHTML_SRC}/platform"
        "${KHTML_SRC}/compat"
        "${KHTML_SRC}/css"
        "${KHTML_SRC}/xpath"
        "${KHTML_BIN}/css"
    PRIVATE
        ${JPEG_INCLUDE_DIR}
        ${GIF_INCLUDE_DIR}
        ${PNG_INCLUDE_DIRS}
)

target_compile_options(neonexus_engine PRIVATE
    -Wno-deprecated-declarations
    -Wno-unused-parameter
    -Wno-sign-compare
    -Wno-expansion-to-defined
    -Wno-switch
    -Wno-overloaded-virtual
    -Wno-register
)

target_link_libraries(neonexus_engine
    PUBLIC
        neonexus_kjs
        neonexus_quickjs
        Qt6::Core
        Qt6::Gui
        Qt6::Widgets
        Qt6::Network
        Qt6::PrintSupport
        Qt6::Xml
        Qt6::Core5Compat
    PRIVATE
        ${JPEG_LIBRARIES}
        ${GIF_LIBRARIES}
        ${PNG_LIBRARIES}
        ZLIB::ZLIB
)
