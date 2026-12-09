import os
import re
import subprocess

# 生成 appversion（供 CMake 解析 VERSION_MAJOR/MINOR/PATCH 与资源文件使用）。
# 兼容没有 tag 的 fork：此时退回读取仓库里已有的 appversion，或默认 0.0.0。
# 始终输出严格的 "数字.数字.数字"，否则 Windows 资源编译器 RC2127 会失败。

SEMVER_RE = re.compile(r'^(\d+)\.(\d+)\.(\d+)')


def run(args):
    try:
        return subprocess.check_output(args, stderr=subprocess.DEVNULL).decode('utf-8', 'ignore').strip()
    except Exception:
        return ''


def normalize(raw):
    if not raw:
        return ''
    raw = raw.strip().lstrip('vV')
    m = SEMVER_RE.match(raw)
    if not m:
        return ''
    return '%s.%s.%s' % (m.group(1), m.group(2), m.group(3))


def main():
    version_file = os.path.abspath(os.path.join(os.path.dirname(__file__), '..', 'QtScrcpy', 'appversion'))

    # 1) 尝试从最近的 tag 取版本
    tag = run(['git', 'describe', '--tags', '--abbrev=0'])
    version = normalize(tag)

    # 2) 没有可用 tag：保留仓库里已有的合法版本号
    if not version and os.path.isfile(version_file):
        with open(version_file, 'r', encoding='utf-8', errors='ignore') as f:
            version = normalize(f.read())

    # 3) 兜底
    if not version:
        version = '0.0.0'

    with open(version_file, 'w', encoding='utf-8') as f:
        f.write(version)
    print('version:', version)


if __name__ == '__main__':
    main()
