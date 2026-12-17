#include "proj_view.h"

typedef struct writer_s {
	dst_t dst;
	int failed;
} writer_t;

static void emit(writer_t *writer, strv_t text)
{
	if (!text.len || writer->failed) {
		return;
	}
	writer->failed = dputs(writer->dst, text) != text.len;
	writer->dst.off += text.len;
}

static void escape(writer_t *writer, strv_t text)
{
	static const char hex[] = "0123456789abcdef";
	size_t start = 0;
	for (size_t i = 0; i < text.len; i++) {
		unsigned char c = (unsigned char)text.data[i];
		if (c >= 32 && c != '"' && c != '\\') {
			continue;
		}
		emit(writer, STRVN(text.data + start, i - start));
		if (c < 32) {
			char code[] = {'\\', 'u', '0', '0', hex[c >> 4], hex[c & 15]};
			emit(writer, STRVN(code, sizeof(code)));
		} else {
			emit(writer, STRV("\\"));
			emit(writer, STRVN(text.data + i, 1));
		}
		start = i + 1;
	}
	if (start < text.len) {
		emit(writer, STRVN(text.data + start, text.len - start));
	}
}

static void quoted(writer_t *writer, strv_t text)
{
	emit(writer, STRV("\""));
	escape(writer, text);
	emit(writer, STRV("\""));
}

static void write_target(writer_t *writer, const target_view_t *target)
{
	emit(writer, STRV("{\"package\": "));
	quoted(writer, target->package);
	emit(writer, STRV(", \"target\": "));
	quoted(writer, target->name);
	emit(writer, STRV(", \"type\": "));
	quoted(writer, strv_cstr(target->type));
	emit(writer, STRV(", \"sources\": ["));
	if (target->source.len) {
		quoted(writer, STRVS(target->source));
	}
	emit(writer, STRV("], \"dependencies\": ["));
	for (uint i = 0; i < target->dep_count; i++) {
		const target_view_t *dep = target->deps[i];
		emit(writer, i ? STRV(", \"") : STRV("\""));
		escape(writer, dep->package);
		emit(writer, STRV(":"));
		escape(writer, dep->name);
		emit(writer, STRV("\""));
	}
	if (target->unresolved.cnt) {
		emit(writer, STRV("], \"unresolved\": ["));
		for (uint i = 0; i < target->unresolved.cnt; i++) {
			if (i) {
				emit(writer, STRV(", "));
			}
			const strv_t *name = arr_get(&target->unresolved, i);
			quoted(writer, *name);
		}
	}
	emit(writer, STRV("], \"output\": "));
	if (target->output.len) {
		quoted(writer, STRVS(target->output));
	} else {
		emit(writer, STRV("null"));
	}
	emit(writer, STRV("}"));
}

int proj_view_json(const proj_view_t *view, dst_t dst)
{
	if (!view || !view->proj) {
		return 1;
	}
	writer_t writer = {.dst = dst};
	emit(&writer, STRV("{\"project\": "));
	quoted(&writer, proj_get_str(view->proj, view->proj->name));
	emit(&writer, STRV(", \"architecture\": "));
	quoted(&writer, view->arch);
	emit(&writer, STRV(", \"configuration\": "));
	quoted(&writer, view->config);
	emit(&writer, STRV(", \"missing\": ["));
	uint i = 0;
	strv_t name;
	strbuf_foreach(&view->proj->missing, i, name)
	{
		if (i) {
			emit(&writer, STRV(", "));
		}
		quoted(&writer, name);
	}
	emit(&writer, STRV("], \"targets\": [\n"));
	for (i = 0; i < view->count; i++) {
		if (i) {
			emit(&writer, STRV(",\n"));
		}
		write_target(&writer, view->targets[i]);
	}
	emit(&writer, STRV("\n]}\n"));
	return writer.failed;
}
