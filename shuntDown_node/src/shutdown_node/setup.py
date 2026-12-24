from setuptools import setup

package_name = 'shutdown_node'
share = 'share/' + package_name

setup(
    name=package_name,
    version='0.1.0',
    packages=[package_name],
    data_files=[
        ('share/ament_index/resource_index/packages', ['resource/' + package_name]),
        (share, ['package.xml']),
        (share + '/config', ['config/shutdown.yaml']),
        (share + '/launch', ['launch/shutdown.launch.py']),
    ],
    install_requires=['setuptools', 'PyYAML'],
    zip_safe=False,
    maintainer='luo',
    maintainer_email='luo@localhost.localdomain',
    description='Forward D1 emergency events to an external device shutdown API.',
    license='Proprietary',
    tests_require=['pytest'],
    entry_points={'console_scripts': ['shutdown_node = shutdown_node.node:main']},
)
