// ============================================================================
// File: src/codegen/c_emit.hpp
// Purpose: Self-contained C emitter from LIR with structs, arrays, and dyn dispatch
// ============================================================================
#pragma once

#include <string>
#include <string_view>

#include "../ir/lir.hpp"
#include "../support/format.hpp"

namespace zephyr::codegen {
namespace detail {

[[nodiscard]] inline std::string escape_c_string(std::string_view input) {
    std::string out;
    out.reserve(input.size() + 2U);
    for (const char ch : input) {
        switch (ch) {
        case '\\': out += "\\\\"; break;
        case '"': out += "\\\""; break;
        case '\n': out += "\\n"; break;
        case '\r': out += "\\r"; break;
        case '\t': out += "\\t"; break;
        default: out.push_back(ch); break;
        }
    }
    return out;
}

[[nodiscard]] inline std::string sanitize_fn_name(std::string_view name) {
    if (name == "main") {
        return "zephyr_main";
    }
    std::string out = "zf_";
    for (const char ch : name) {
        if ((ch >= 'a' && ch <= 'z') || (ch >= 'A' && ch <= 'Z') ||
            (ch >= '0' && ch <= '9') || ch == '_') {
            out.push_back(ch);
        } else {
            out.push_back('_');
        }
    }
    return out;
}

} // namespace detail

/// Emit a standalone C source file implementing the LIR module.
[[nodiscard]] inline std::string emit_c(const ir::LirModule& module) {
    std::string out;
    out += "#include <math.h>\n"
           "#include <stdint.h>\n"
           "#include <stdio.h>\n"
           "#include <stdlib.h>\n"
           "#include <string.h>\n\n"
           "typedef struct ZObj ZObj;\n"
           "typedef struct { int kind; int64_t i; double f; const char* s; ZObj* o; } ZVal;\n"
           "struct ZObj {\n"
           "    const char* tag;\n"
           "    const char* parent;\n"
           "    int n_fields;\n"
           "    const char* keys[64];\n"
           "    ZVal vals[64];\n"
           "    int len;\n"
           "    ZVal* items;\n"
           "};\n"
           "static ZVal z_int(int64_t v) { ZVal r = {0, v, (double)v, \"\", NULL}; return r; }\n"
           "static ZVal z_flt(double v) { ZVal r = {1, (int64_t)v, v, \"\", NULL}; return r; }\n"
           "static ZVal z_str(const char* v) { ZVal r = {2, 0, 0.0, v ? v : \"\", NULL}; return r; }\n"
           "static ZVal z_obj(ZObj* o) { ZVal r = {3, 0, 0.0, \"\", o}; return r; }\n"
           "static ZObj* z_alloc_obj(const char* tag, const char* parent) {\n"
           "    ZObj* o = (ZObj*)calloc(1, sizeof(ZObj));\n"
           "    o->tag = tag ? tag : \"\"; o->parent = parent ? parent : \"\";\n"
           "    return o;\n"
           "}\n"
           "static ZVal z_get_field(ZVal obj, const char* key) {\n"
           "    if (obj.kind != 3 || !obj.o) return z_int(0);\n"
           "    if (strcmp(key, \"$tag\") == 0) return z_str(obj.o->tag);\n"
           "    for (int i = 0; i < obj.o->n_fields; ++i) {\n"
           "        if (strcmp(obj.o->keys[i], key) == 0) return obj.o->vals[i];\n"
           "    }\n"
           "    return z_int(0);\n"
           "}\n"
           "static ZVal z_new_array(int n, ZVal* elems) {\n"
           "    ZObj* o = z_alloc_obj(\"$array\", \"\");\n"
           "    o->len = n;\n"
           "    o->items = n > 0 ? (ZVal*)calloc((size_t)n, sizeof(ZVal)) : NULL;\n"
           "    for (int i = 0; i < n; ++i) o->items[i] = elems[i];\n"
           "    return z_obj(o);\n"
           "}\n"
           "static ZVal z_index(ZVal obj, ZVal idx) {\n"
           "    if (obj.kind != 3 || !obj.o || !obj.o->items) return z_int(0);\n"
           "    if (idx.i < 0 || idx.i >= obj.o->len) return z_int(0);\n"
           "    return obj.o->items[idx.i];\n"
           "}\n"
           "static void z_set_index(ZVal obj, ZVal idx, ZVal val) {\n"
           "    if (obj.kind != 3 || !obj.o || !obj.o->items) return;\n"
           "    if (idx.i >= 0 && idx.i < obj.o->len) obj.o->items[idx.i] = val;\n"
           "}\n"
           "static void z_print(ZVal v, int nl) {\n"
           "    if (v.kind == 2) printf(\"%s\", v.s);\n"
           "    else if (v.kind == 1) printf(\"%g\", v.f);\n"
           "    else printf(\"%lld\", (long long)v.i);\n"
           "    if (nl) putchar('\\n');\n"
           "}\n"
           "static ZVal z_concat(const char* a, const char* b) {\n"
           "    size_t la = strlen(a), lb = strlen(b);\n"
           "    char* buf = (char*)malloc(la + lb + 1);\n"
           "    memcpy(buf, a, la); memcpy(buf + la, b, lb + 1);\n"
           "    return z_str(buf);\n"
           "}\n"
           "static ZVal z_builtin(const char* name, int argc, ZVal* a) {\n"
           "    if (strcmp(name, \"abs\") == 0 && argc >= 1) return z_int(a[0].i < 0 ? -a[0].i : a[0].i);\n"
           "    if (strcmp(name, \"min\") == 0 && argc >= 2) return z_int(a[0].i < a[1].i ? a[0].i : a[1].i);\n"
           "    if (strcmp(name, \"max\") == 0 && argc >= 2) return z_int(a[0].i > a[1].i ? a[0].i : a[1].i);\n"
           "    if (strcmp(name, \"sqrt\") == 0 && argc >= 1) return z_flt(sqrt(a[0].f));\n"
           "    if (strcmp(name, \"pow\") == 0 && argc >= 2) return z_flt(pow(a[0].f, a[1].f));\n"
           "    if (strcmp(name, \"floor\") == 0 && argc >= 1) return z_flt(floor(a[0].f));\n"
           "    if (strcmp(name, \"ceil\") == 0 && argc >= 1) return z_flt(ceil(a[0].f));\n"
           "    if (strcmp(name, \"round\") == 0 && argc >= 1) return z_flt(round(a[0].f));\n"
           "    if (strcmp(name, \"sin\") == 0 && argc >= 1) return z_flt(sin(a[0].f));\n"
           "    if (strcmp(name, \"cos\") == 0 && argc >= 1) return z_flt(cos(a[0].f));\n"
           "    if (strcmp(name, \"tan\") == 0 && argc >= 1) return z_flt(tan(a[0].f));\n"
           "    if (strcmp(name, \"fabs\") == 0 && argc >= 1) return z_flt(fabs(a[0].f));\n"
           "    if (strcmp(name, \"clamp\") == 0 && argc >= 3) { double x=a[0].f; return z_flt(x<a[1].f?a[1].f:(x>a[2].f?a[2].f:x)); }\n"
           "    if (strcmp(name, \"lerp\") == 0 && argc >= 3) return z_flt(a[0].f + (a[1].f - a[0].f) * a[2].f);\n"
           "    if (strcmp(name, \"i32\") == 0 && argc >= 1) return z_int((int64_t)a[0].f);\n"
           "    if (strcmp(name, \"f64\") == 0 && argc >= 1) return z_flt((double)a[0].i);\n"
           "    if (strcmp(name, \"bool\") == 0 && argc >= 1) return z_int(a[0].i != 0);\n"
           "    if (strcmp(name, \"len\") == 0 && argc >= 1) return z_int((int64_t)strlen(a[0].s));\n"
           "    if (strcmp(name, \"concat\") == 0 && argc >= 2) return z_concat(a[0].s, a[1].s);\n"
           "    if (strcmp(name, \"contains\") == 0 && argc >= 2) return z_int(strstr(a[0].s, a[1].s) != NULL);\n"
           "    if (strcmp(name, \"starts_with\") == 0 && argc >= 2) return z_int(strncmp(a[0].s, a[1].s, strlen(a[1].s)) == 0);\n"
           "    if (strcmp(name, \"ends_with\") == 0 && argc >= 2) {\n"
           "        size_t la = strlen(a[0].s), lb = strlen(a[1].s);\n"
           "        return z_int(la >= lb && strcmp(a[0].s + la - lb, a[1].s) == 0);\n"
           "    }\n"
           "    if (strcmp(name, \"to_string\") == 0 && argc >= 1) {\n"
           "        char* b = (char*)malloc(32); snprintf(b, 32, \"%lld\", (long long)a[0].i); return z_str(b);\n"
           "    }\n"
           "    if (strcmp(name, \"array_len\") == 0 && argc >= 1 && a[0].kind == 3 && a[0].o) return z_int(a[0].o->len);\n"
           "    if (strcmp(name, \"array_push\") == 0 && argc >= 2 && a[0].kind == 3 && a[0].o) {\n"
           "        int n = a[0].o->len + 1;\n"
           "        ZObj* o = z_alloc_obj(\"$array\", \"\"); o->len = n;\n"
           "        o->items = (ZVal*)calloc((size_t)n, sizeof(ZVal));\n"
           "        for (int i = 0; i < a[0].o->len; ++i) o->items[i] = a[0].o->items[i];\n"
           "        o->items[n - 1] = a[1]; return z_obj(o);\n"
           "    }\n"
           "    return z_int(0);\n"
           "}\n"
           "typedef ZVal (*ZFn)(int argc, ZVal* argv);\n"
           "typedef struct { const char* name; ZFn fn; } ZFnEntry;\n\n";

    // Forward declarations
    for (const ir::LirFunction& fn : module.functions) {
        out += "static ZVal " + detail::sanitize_fn_name(fn.name) + "(int argc, ZVal* argv);\n";
    }
    out += "\nstatic const ZFnEntry z_fn_table[] = {\n";
    for (const ir::LirFunction& fn : module.functions) {
        out += "    {\"" + detail::escape_c_string(fn.name) + "\", " +
               detail::sanitize_fn_name(fn.name) + "},\n";
    }
    out += "    {NULL, NULL}\n};\n\n";

    out += "static ZFn z_find_fn(const char* name) {\n"
           "    for (int i = 0; z_fn_table[i].name != NULL; ++i) {\n"
           "        if (strcmp(z_fn_table[i].name, name) == 0) return z_fn_table[i].fn;\n"
           "    }\n"
           "    return NULL;\n"
           "}\n"
           "static ZVal z_dispatch(const char* method, const char* trait, int argc, ZVal* argv) {\n"
           "    char buf[256];\n"
           "    if (argc > 0 && argv[0].kind == 3 && argv[0].o && argv[0].o->tag[0]) {\n"
           "        snprintf(buf, sizeof(buf), \"%s::%s\", argv[0].o->tag, method);\n"
           "        ZFn f = z_find_fn(buf);\n"
           "        if (f) return f(argc, argv);\n"
           "        if (argv[0].o->parent[0]) {\n"
           "            snprintf(buf, sizeof(buf), \"%s::%s\", argv[0].o->parent, method);\n"
           "            f = z_find_fn(buf);\n"
           "            if (f) return f(argc, argv);\n"
           "        }\n"
           "    }\n"
           "    snprintf(buf, sizeof(buf), \"%s::%s\", trait, method);\n"
           "    ZFn f = z_find_fn(buf);\n"
           "    return f ? f(argc, argv) : z_int(0);\n"
           "}\n\n";

    for (const ir::LirFunction& fn : module.functions) {
        const u32 slots = fn.slot_count < 16U ? 16U : fn.slot_count;
        out += "static ZVal " + detail::sanitize_fn_name(fn.name) + "(int argc, ZVal* argv) {\n";
        out += zephyr::format("    ZVal s[{}]; memset(s, 0, sizeof(s));\n", slots);
        out += "    ZVal st[256]; int sp = 0;\n"
               "    for (int i = 0; i < argc && i + 1 < " + std::to_string(slots) + "; ++i) s[i + 1] = argv[i];\n";

        for (usize i = 0; i < fn.instructions.size(); ++i) {
            const ir::LirInstr& ins = fn.instructions[i];
            out += zephyr::format("L{}: ;\n", i);
            switch (ins.op) {
            case ir::LirOp::Push:
                out += zephyr::format("    st[sp++] = z_int({});\n", ins.immediate);
                break;
            case ir::LirOp::PushFloat:
                out += zephyr::format("    st[sp++] = z_flt({});\n", ins.floating);
                break;
            case ir::LirOp::PushStr:
                out += "    st[sp++] = z_str(\"" + detail::escape_c_string(ins.text) + "\");\n";
                break;
            case ir::LirOp::Load:
            case ir::LirOp::LoadCell:
                out += zephyr::format("    st[sp++] = s[{}];\n", ins.slot);
                break;
            case ir::LirOp::Store:
            case ir::LirOp::StoreCell:
                out += zephyr::format("    if (sp > 0) s[{}] = st[--sp];\n", ins.slot);
                break;
            case ir::LirOp::Alloc:
                out += zephyr::format("    s[{}] = z_int(0);\n", ins.slot);
                break;
            case ir::LirOp::NewArray:
                out += zephyr::format("    {{ ZVal args[64]; int n={}; "
                                      "for(int k=n-1;k>=0;--k) args[k]=st[--sp]; "
                                      "st[sp++]=z_new_array(n, args); }}\n", ins.argc);
                break;
            case ir::LirOp::Index:
                out += "    { ZVal idx=st[--sp], obj=st[--sp]; st[sp++]=z_index(obj, idx); }\n";
                break;
            case ir::LirOp::SetIndex:
                out += "    { ZVal val=st[--sp], idx=st[--sp], obj=st[--sp]; z_set_index(obj, idx, val); }\n";
                break;
            case ir::LirOp::NewStruct: {
                const std::string raw =
                    ins.text.rfind("$class:", 0U) == 0U ? ins.text.substr(7U) : ins.text;
                const usize sep = raw.find('|');
                const std::string tag = raw.substr(0U, sep);
                const std::string parent = sep == std::string::npos ? "" : raw.substr(sep + 1U);
                out += zephyr::format("    {{ ZObj* o=z_alloc_obj(\"{}\", \"{}\"); int n={}; "
                                      "ZVal vals[64]; for(int k=n-1;k>=0;--k) vals[k]=st[--sp]; "
                                      "o->n_fields=n;\n",
                                      detail::escape_c_string(tag),
                                      detail::escape_c_string(parent),
                                      ins.argc);
                for (usize k = 0; k < ins.field_names.size() && k < ins.argc; ++k) {
                    out += zephyr::format("      o->keys[{}]=\"{}\"; o->vals[{}]=vals[{}];\n",
                                          k, detail::escape_c_string(ins.field_names[k]), k, k);
                }
                out += "      st[sp++]=z_obj(o); }\n";
                break;
            }
            case ir::LirOp::NewVariant:
                out += zephyr::format("    {{ ZObj* o=z_alloc_obj(\"{}\", \"\"); int n={}; "
                                      "ZVal vals[64]; for(int k=n-1;k>=0;--k) vals[k]=st[--sp]; "
                                      "o->n_fields=n; for(int k=0;k<n;++k){{ o->keys[k]=\"\"; o->vals[k]=vals[k]; }} "
                                      "st[sp++]=z_obj(o); }}\n",
                                      detail::escape_c_string(ins.text), ins.argc);
                break;
            case ir::LirOp::GetField:
                out += "    { ZVal obj=st[--sp]; st[sp++]=z_get_field(obj, \"" +
                       detail::escape_c_string(ins.text) + "\"); }\n";
                break;
            case ir::LirOp::DispatchCall: {
                const std::string encoded = ins.text.size() >= 10U ? ins.text.substr(10U) : ins.text;
                const usize sep = encoded.find('|');
                const std::string method = encoded.substr(0U, sep);
                const std::string trait = sep == std::string::npos ? "" : encoded.substr(sep + 1U);
                out += zephyr::format("    {{ ZVal args[16]; int n={}; "
                                      "for(int k=n-1;k>=0;--k) args[k]=st[--sp]; "
                                      "st[sp++]=z_dispatch(\"{}\", \"{}\", n, args); }}\n",
                                      ins.argc,
                                      detail::escape_c_string(method),
                                      detail::escape_c_string(trait));
                break;
            }
            case ir::LirOp::Neg:
                out += "    if (sp > 0) st[sp-1] = z_int(-st[sp-1].i);\n";
                break;
            case ir::LirOp::Not:
                out += "    if (sp > 0) st[sp-1] = z_int(!st[sp-1].i);\n";
                break;
            case ir::LirOp::Add:
                out += "    { ZVal b=st[--sp], a=st[--sp]; st[sp++]=z_int(a.i+b.i); }\n";
                break;
            case ir::LirOp::Sub:
                out += "    { ZVal b=st[--sp], a=st[--sp]; st[sp++]=z_int(a.i-b.i); }\n";
                break;
            case ir::LirOp::Mul:
                out += "    { ZVal b=st[--sp], a=st[--sp]; st[sp++]=z_int(a.i*b.i); }\n";
                break;
            case ir::LirOp::Div:
                out += "    { ZVal b=st[--sp], a=st[--sp]; st[sp++]=z_int(b.i?a.i/b.i:0); }\n";
                break;
            case ir::LirOp::Mod:
                out += "    { ZVal b=st[--sp], a=st[--sp]; st[sp++]=z_int(b.i?a.i%b.i:0); }\n";
                break;
            case ir::LirOp::Eq:
                out += "    { ZVal b=st[--sp], a=st[--sp]; st[sp++]=z_int(a.i==b.i); }\n";
                break;
            case ir::LirOp::NotEq:
                out += "    { ZVal b=st[--sp], a=st[--sp]; st[sp++]=z_int(a.i!=b.i); }\n";
                break;
            case ir::LirOp::Lt:
                out += "    { ZVal b=st[--sp], a=st[--sp]; st[sp++]=z_int(a.i<b.i); }\n";
                break;
            case ir::LirOp::Gt:
                out += "    { ZVal b=st[--sp], a=st[--sp]; st[sp++]=z_int(a.i>b.i); }\n";
                break;
            case ir::LirOp::LtEq:
                out += "    { ZVal b=st[--sp], a=st[--sp]; st[sp++]=z_int(a.i<=b.i); }\n";
                break;
            case ir::LirOp::GtEq:
                out += "    { ZVal b=st[--sp], a=st[--sp]; st[sp++]=z_int(a.i>=b.i); }\n";
                break;
            case ir::LirOp::And:
                out += "    { ZVal b=st[--sp], a=st[--sp]; st[sp++]=z_int(a.i&&b.i); }\n";
                break;
            case ir::LirOp::Or:
                out += "    { ZVal b=st[--sp], a=st[--sp]; st[sp++]=z_int(a.i||b.i); }\n";
                break;
            case ir::LirOp::FAdd:
                out += "    { ZVal b=st[--sp], a=st[--sp]; st[sp++]=z_flt(a.f+b.f); }\n";
                break;
            case ir::LirOp::FSub:
                out += "    { ZVal b=st[--sp], a=st[--sp]; st[sp++]=z_flt(a.f-b.f); }\n";
                break;
            case ir::LirOp::FMul:
                out += "    { ZVal b=st[--sp], a=st[--sp]; st[sp++]=z_flt(a.f*b.f); }\n";
                break;
            case ir::LirOp::FDiv:
                out += "    { ZVal b=st[--sp], a=st[--sp]; st[sp++]=z_flt(a.f/b.f); }\n";
                break;
            case ir::LirOp::FEq:
                out += "    { ZVal b=st[--sp], a=st[--sp]; st[sp++]=z_int(a.f==b.f); }\n";
                break;
            case ir::LirOp::FNotEq:
                out += "    { ZVal b=st[--sp], a=st[--sp]; st[sp++]=z_int(a.f!=b.f); }\n";
                break;
            case ir::LirOp::FLt:
                out += "    { ZVal b=st[--sp], a=st[--sp]; st[sp++]=z_int(a.f<b.f); }\n";
                break;
            case ir::LirOp::FGt:
                out += "    { ZVal b=st[--sp], a=st[--sp]; st[sp++]=z_int(a.f>b.f); }\n";
                break;
            case ir::LirOp::FLtEq:
                out += "    { ZVal b=st[--sp], a=st[--sp]; st[sp++]=z_int(a.f<=b.f); }\n";
                break;
            case ir::LirOp::FGtEq:
                out += "    { ZVal b=st[--sp], a=st[--sp]; st[sp++]=z_int(a.f>=b.f); }\n";
                break;
            case ir::LirOp::IntToFloat:
                out += "    if (sp > 0) st[sp-1] = z_flt((double)st[sp-1].i);\n";
                break;
            case ir::LirOp::FloatToInt:
                out += "    if (sp > 0) st[sp-1] = z_int((int64_t)st[sp-1].f);\n";
                break;
            case ir::LirOp::Print:
                out += "    if (sp > 0) z_print(st[--sp], 0);\n";
                break;
            case ir::LirOp::Println:
                out += "    if (sp > 0) z_print(st[--sp], 1);\n";
                break;
            case ir::LirOp::Jump:
                out += zephyr::format("    goto L{};\n", ins.target);
                break;
            case ir::LirOp::JumpIfFalse:
                out += zephyr::format("    if (sp > 0 && !st[--sp].i) goto L{};\n", ins.target);
                break;
            case ir::LirOp::Return:
                out += "    return sp > 0 ? st[--sp] : z_int(0);\n";
                break;
            case ir::LirOp::Call:
                out += zephyr::format(
                    "    {{ ZVal args[16]; int n={}; "
                    "for(int k=n-1;k>=0;--k) args[k]=st[--sp]; "
                    "ZFn f=z_find_fn(\"{}\"); "
                    "st[sp++]=f?f(n,args):z_builtin(\"{}\",n,args); }}\n",
                    ins.argc, detail::escape_c_string(ins.text),
                    detail::escape_c_string(ins.text));
                break;
            default:
                break;
            }
        }
        out += "    return sp > 0 ? st[--sp] : z_int(0);\n}\n\n";
    }

    out += "int main(void) {\n"
           "    (void)zephyr_main(0, NULL);\n"
           "    return 0;\n"
           "}\n";
    return out;
}

} // namespace zephyr::codegen
