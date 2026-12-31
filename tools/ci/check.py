"""在独立构建目录复跑库、示例和迁移后的安装包宿主。"""

import argparse
import os
from pathlib import Path
import subprocess
import tempfile


ROOT = Path(__file__).resolve().parents[2]


def run(*command, env=None):
    print('+', *command, flush=True)
    subprocess.run(command, cwd=ROOT, env=env, check=True)


def check(work, config, core_only):
    def build_and_test(source, build, *options, env=None):
        run('cmake', '-S', source, '-B', build, '-G', 'Ninja', f'-DCMAKE_BUILD_TYPE={config}',
            '-DCMAKE_CXX_STANDARD=17', *options)
        run('cmake', '--build', build)
        run('ctest', '--test-dir', build, '--no-tests=error', '--output-on-failure', env=env)

    library = work / 'library'
    original = work / 'original'
    prefix = work / 'relocated'
    build_and_test(ROOT, library, f'-DCMAKE_INSTALL_PREFIX={original}', '-DCMAKE_INSTALL_LIBDIR=lib',
                   '-DX76C_STYLECORE_BUILD_TESTS=ON', '-DX76C_STYLECORE_BUILD_EXAMPLES=ON',
                   f'-DX76C_STYLECORE_BUILD_WIDGETS={"OFF" if core_only else "ON"}',
                   f'-DX76C_STYLECORE_BUILD_SHARED={"OFF" if core_only else "ON"}')
    run('cmake', '--install', library)
    original.rename(prefix)
    hosts = ROOT / 'tests/integration'
    run('cmake', f'-DINSTALLED_LICENSE={prefix / "share/licenses/X76CStyleCore/LICENSE"}',
        '-P', hosts / 'CheckLicenses.cmake')

    # 让消费工程和运行时都选择迁移后的包，不能靠建库目录里的动态库通过。
    package_dir = prefix / 'lib/cmake/X76CStyleCore'
    if not (package_dir / 'X76CStyleCoreConfig.cmake').is_file():
        raise FileNotFoundError(package_dir)
    package = f'-DX76CStyleCore_DIR={package_dir}'
    cache = (library / 'CMakeCache.txt').read_text(encoding='utf-8')
    version = next(line.split('=', 1)[1] for line in cache.splitlines() if line.startswith('CMAKE_PROJECT_VERSION:'))
    env = os.environ.copy()
    key, folder = ('PATH', 'bin') if os.name == 'nt' else ('LD_LIBRARY_PATH', 'lib')
    env[key] = os.pathsep.join(filter(None, [str(prefix / folder), env.get(key)]))
    build_and_test(hosts / 'TokenIdHost', work / 'token', package, '-DTOKEN_ID_HOST_USE_PACKAGE=ON',
                   f'-DHOST_VERSION_REQUEST={version};EXACT', f'-DHOST_EXPECT_VERSION={version}', env=env)
    if not core_only:
        build_and_test(hosts / 'FirstJoint', work / 'joint', package, env=env)


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('config', choices=['Debug', 'Release'])
    parser.add_argument('--core-static', action='store_true', help='只构建静态核心和路径 A，不接入 Widgets')
    args = parser.parse_args()
    with tempfile.TemporaryDirectory() as directory:
        check(Path(directory), args.config, args.core_static)
