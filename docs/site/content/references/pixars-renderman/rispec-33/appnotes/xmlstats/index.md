---
title: "Using XML Frame Statistics"
draft: true
sidebar: references
weight: 100
# Pixar's text, reproduced under permission (not built until the permission is signed: draft).
---

January 2006

---

# <a id="SECTION00010000000000000000"></a> 1 Introduction

Starting with Release 13 of *PhotoRealistic RenderMan*, per-frame
statistics are output in a simple XML format. A stylesheet allows the
results to be viewed in a Web browser. Customized queries and reports can be
implemented with modest effort using a variety of off-the-shelf XML
technologies.

Statistics output is controlled by the following RIB options:

```
    Option "statistics" "endofframe" [ N ]
    Option "statistics" "filename" [ "filename.txt" ]
    Option "statistics" "xmlfilename" [ "filename.xml" ]
```

where N is either 0 or 1. (Values greater than 1 are permitted, but do not
increase the level of detail. The level of detail is now controlled by
post-processing the XML file.)

A brief plain-text summary of the statistics is written to one file, while a
full XML report is written to another file. Statistics are no longer
accumulated in the output file from one render to the next.

Either filename may be the empty string, which disables that kind of output,
or "stdout", in which case the output is displayed on the console. (Note
that XML written to stdout might not be well formed if procedural or shader
plugins also write to stdout.) The default values of "filename" is "stdout", and the default value of "xmlfilename" is the empty string.
These defaults can be changed by editing the RenderMan configuration file (etc/rendermn.ini).

The "xmlfilename" can be set to a special value, "usefilename",
which indicates that XML statistics should be written to the filename that
would normally receive the plain-text statistics. Doing so can facilitate
incorporating XML statistics into pipelines without requiring changes to RIB
generators.

## <a id="SECTION00011000000000000000"></a> 1.1 Browsing statistics

To browse the statistics, simply load the .xml file into
your Web browser. By default, it is linked to a stylesheet that
generates an interactive report like the following:

![](screenshot.gif)

JavaScript should be enabled for best results. The default statistics
stylesheet is supported by Internet Explorer 6, Netscape 7, Firefox, and
Safari.

## <a id="SECTION00012000000000000000"></a> 1.2 XML stylesheet location

The XML file contains an &lt;xml-stylesheet> tag that specifies the
location of a stylesheet. Sometimes the Web browser is unable to locate the
stylesheet. This commonly occurs if the statistics are generated on a
renderfarm but viewed on workstation that does not have the stylesheet in the
same location.

The location of the XML stylesheet can be specified by the following RIB
option:

```
    Option "statistics" "stylesheet" [ "URL" ]
```

The URL can be relative (e.g. a filename). See Section [4](#sec.XSLT) for
more information on creating a custom stylesheet.

Alterntively, the location of the stylesheet can be specified in the rendermn.ini configuration file, which is located in the etc
subdirectory of the RenderMan installation directory. Administrators of large
installations may find it convenient to copy the default stylesheet to a
central location (e.g. a Web server) and update rendermn.ini to
reference that location:

```
    /prman/statistics/stylesheet   http://megacorp.com/render/style.xml
```

However, beware that "cross-domain security" featuers in some browsers
do not permit an XML file to use a stylesheet in a different domain
(e.g. if the XML is loaded from the local filesystem, the stylesheet
cannot be loaded from a web server).

The default stylesheet is normally located in
$RMANTREE/etc/html where $RMANTREE is the
location of the RenderMan installation directory.
The current stylesheet filename is rmStatsHtml\_1.1.xml,
but subsequent releases will likely use a different version number.

## <a id="SECTION00013000000000000000"></a> 1.3 Converting to HTML

If necessary, an offline processor can be used to convert the statistics XML
to HTML using a stylesheet. This allows statistics to be viewed in
Opera and older versions of other Web browsers.

To convert the statistics XML file to HTML, use a command-line XSLT processor
like xsltproc, which is distributed with libxslt
(<a id="tex2html1"></a><http://xmlsoft.org/XSLT>). See the XSLT FAQ
for other tools
(<a id="tex2html2"></a><http://www.dpawson.co.uk/xsl/xslfaq.html>).

## <a id="SECTION00014000000000000000"></a> 1.4 Converting to text

The statistics XML file can be converted to text using a Python script, statsinfo.py, which resides in the same directory as the prman
executable (i.e. $RMANTREE/bin). By default it shows summary timing
and memory usage informtion:

```
        > statsinfo.py stats.xml
        Timer summary:                  elapsed
          Total time:                    3:48.0
          All procedurals:               0:00.0
          All shading:                   2:42.9
            Displacement shading time:   0:00.0
            Surface shading time:        2:41.8
            Atmosphere shading time:     0:00.0
            Light shading time:          0:00.2

        Memory summary:                 peak MB
          Ray accelerator memory:          3.39
          Traceable prim memory:           8.44
          GUT caches:                     60.00
          Grid memory:                     8.17
          GPrim memory:                    5.27
          Static GOP memory:               1.90
          Dynamic GOP memory:              3.19
          Vertex vector memory:           19.72
          Trim curve memory:               7.16
          Total shading storage:          24.31
          Visible points storage:          0.99
          Micropolygon storage:            3.57
```

The entire XML file can be converted to text using the -a command-line
argument (see the statsinfo.py man page for more information).
This is often useful for writing simple scripts that extract specific
statistics. More sophisticated scripts should read the XML file
directly, as described in Section [5](#sec.python).

## <a id="SECTION00015000000000000000"></a> 1.5 Flattening and converting to CSV

Scripting with statistics XML is complicated by the fact that the actual
statistics in an XML tree are nested inside XML nodes that provide additional
structure (e.g. grouping statistics by frame, subsystem, etc.)
Importing statistics into a database is similarly complicated by the
fact that statistics are not uniquely named. For example, there are
separate "filterTime" statistics for textures, environments, and
shadows.

The XML structure can be *flattened* using a Python script,  statsflatten.py, which resides in the same directory as the prman
executable (i.e. $RMANTREE/bin). By default, flattening the XML file
produces an XML file that is easier to parse. The names of the statistics in
the flattened XML include their "path" in the original XML tree, which is
more suitable for use as a key in a database. For example:

```
/frame1/texture/textureFiltering/filterTime
/frame1/texture/environmentFiltering/filterTime
/frame1/texture/shadowFiltering/filterTime
```

The output can optionally be written as comma-separated values (CSV),
which simplifies importing statistics into a spreadsheet or database.

## <a id="SECTION00015000000000000000"></a> 1.5 Comparing differences

A statistics file can be compared to baseline statistics from a previous
render using the statsdiff.py script:

```
        statsdiff.py stats.xml baseline.xml > diff.xml
```

or alternatively,

```
        statsdiff.py -o diff.xml stats.xml baseline.xml
```

After running the script, simply load the output into a Web browser to view
the differences. The output is simply a copy of the input statistics with a
"delta'' attribute in each XML node that differs, which is displayed
as a percentage by the XML stylesheet.

By default, differences of less than 2% are ignored. The difference
threshold can be specified using the "-t" comand-line argument.
The threshold is typically a value between 0 and 1; for example a 5%
difference threshold would be specfied as follows:

```
        statsdiff.py -t .05 stats.xml baseline.xml > diff.xml
```

For more information, see the statsdiff.py man page.

---

# <a id="SECTION00020000000000000000"></a> 2 Reporting plugin statistics

RenderMan plugins (DSOs) can include timing and memory statistics
in the statistics XML file using the <a id="tex2html3"></a>[RixStats
interface](../rix-interfaces-api/class-rix-stats/). In a shader plugin
this is accomplished as follows: (in a procedural plugin, use
<a id="tex2html4"></a>[RxGetRixInterface](../../quickref/rxextensions/#interfaces))

```
    #include "RixInterfaces.h"

    float timeInSeconds;

    RixStats* rixStats = (RixStats*) rslContext->GetRixInterface(RslContext::k_RixStats);
    rixStats->AddTimerStat(&timeInSeconds, "myTimer", "My plugin timer");
```

The AddTimerStat method takes a pointer to a float into which the
plugin records timing information (in seconds), along with a name (which must
be a valid XML token) and a description (which may be empty). AddMemoryStat is similar, except that it takes a pointer to a size\_t
value into which the plugin records memory usage (in bytes). A duplicate call
with the same name as a previously added statistic is ignored (a warning is
generated if a different pointer is specified).

> Note that shader plugins must take care to ensure thread safety when
> recording statistics in global variables. Controlling access with a
> mutex is straightforward. Alternatively, statistics can be recorded in
> per-thread data and then combined at the end of a frame. See the RSL
> Plugin application note or the reference documentation for
> RslContext::SetThreadData for more information.

A plugin can also report arbitrary information in the statistics XML file by
registering a reporting function using the AddReporter method
of RixStats:

```
    void AddReporter(Reporter func);
```

Duplicate registrations of the same reporting function are ignored. If
statistics are enabled, registered reporting funtions are called at the end of
each frame, after the built-in statistics are reported.
A statistics reporter is a function with the following prototype:

```
    void myReporter(RixXmlFile* file) { ... }
```

The reporting function is given an <a id="tex2html5"></a>[RixXmlFile](../rix-interfaces-api/class-rix-xml-file/)
object, which can be written using the following
methods:

```
    void WriteXml(char* format, ...);
    void WriteText(char* format, ...)
```

Conceptually, these methods operate like printf.
The WriteXml method should be used when writing XML tags,
attributes, and numeric values. The WriteText method should be used
when writing other values, since XML requires certain characters to be encoded
(e.g. < is encoded as &lt;). For example:

```
    void myReporter(RixXmlFile* file)
    {
        file->WriteXml ("<stats name=\"myPlugin\">\n");
        file->WriteXml ("    <int name=\"count\"> %i </int>\n", myCounter);
        file->WriteXml ("    <string name=\"info\">\n");
        file->WriteText("        %s\n", myInfo);
        file->WriteXml ("    </string>\n");
        file->WriteXml ("</stats>\n");
    }
```

Reporting functions should generate XML that matches the format
described below, otherwise the default XML stylesheet (and future
utilities) will not operate properly.

---

# <a id="SECTION00030000000000000000"></a> 3 Format of statistics

Informally, statistics XML files have the following format (a more
detailed description is provided in the next section):

- The document is enclosed by
  &lt;rm:statsDoc> ... &lt;/rm:statsDoc>. (The rm prefix
  indicates that the document uses the RenderMan XML namespace.)
- It contains a sequence of lists, each of which is
  enclosed by
  &lt;stats> ... &lt;/stats>.
  - A &lt;stats> list typically represents a
    group of statistics (e.g. texture statistics).
  - Each &lt;stats> tag contains a name attribute and
    an optional description. For example:
    &lt;stats name="texture" description="Texture statistics">
  - &lt;stats> lists may be nested. For example, each frame's
    statistics are enclosed in a &lt;stats> list, which in turn
    contains a &lt;stats> list for texture statistics, etc.
  - A &lt;stats> list may also contain a kind attribute
    that provides additional information about its layout and
    can be used as a formatting hint.
    - kind="frame" is an arbitrary list of statistics
      for one frame of the render.
    - kind="section" is an arbitrary list of statistics that
      typically represents a rendering subsystem. (This is simply a
      formatting hint.)
    - kind="timers" is a list of &lt;timer> statistics
      and nested timer lists.
    - kind="memstats" is a list of &lt;memory> statistics
      and nested memory lists.
    - kind="shaders" is a list of per-shader statistics,
      each of which is an arbitrary &lt;stats> list.
- Individual statistics have the following format:
  - Each statistic contains a name attribute and an optional  description. Names are not unique; for example, the same statistic
    may appear in multiple frames, per-shader statistics lists, etc.
  - *Simple* statistics contain text wrapped in tags like
    &lt;int>,
    &lt;float>, or
    &lt;string>.
  - *Structured* statistics have descriptive tags
    like &lt;timer> and contain a sequence of
    *members* with descriptive tags like &lt;elapsed>.
    Member tags do *not* have name attributes.

Here is a greatly simplified example of a statistics file:

:   ```
    &lt;rm:statsDoc>
        &lt;stats name="system">
            &lt;int name="maxMem">130392040&lt;/int>
            &lt;timer name="totalTime">
                &lt;elapsed>19.5&lt;/elapsed>
                &lt;user>19.1&lt;/user>
                &lt;system>0.3&lt;/system>
            &lt;/timer>
        &lt;/stats>

        &lt;stats name="options">
            &lt;string name="timestamp">Wed Jan 04 12:53:44 PST 2006&lt;/string>
            &lt;stats name="displaylist">
                &lt;stats name="display">
                    &lt;string name="name">dragons.tif&lt;/string>
                    &lt;string name="type">framebuffer&lt;/string>
                    &lt;string name="mode">rgba&lt;/string>
                &lt;/stats>
            &lt;/stats>
        &lt;/stats>
    &lt;/rm:statsDoc>
    ```

Whenever possible, you should not rely on the overall layout of a statistics
file. For example, the following aspects of the format may change with each
*RenderMan* release:

- The type of a particular statistic, and the path required to
  reach it in a document.
- The order and types of the statistics in a particular
  &lt;stats> list.
- The number and names of the &lt;stats> lists in a document.

What can you rely upon? The next section gives an exact answer. Informally,
you can rely upon the following:

- The format of simple statistics (e.g. &lt;int>,
  &lt;float>).
- The format of structured statistics, including the names and types of their
  members.
- The general format of &lt;stats> lists.

Despite these restrictions, it is relatively straightforward to write a report
generator that processes statistics in a generic way (see Section [4](#sec.XSLT)). Querying particular statistics requires
certain compromises; see Section [4](#sec.XSLT) for further
discussion.

## <a id="SECTION00031000000000000000"></a> 3.1 Statistics XML schema

The format of statistics XML files is formally specified by an *XML
Schema*. The current XML schema is located at
<a id="tex2html6"></a><http://renderman.pixar.com/schema/rmStats_1.1.xsd>. (It may be
superseded by newer versions.)
For more information on
XML Schema in general, see <a id="tex2html7"></a><http://www.w3.org/TR/xmlschema-0>. This
section summarizes the statistics schema in human-readable form (a BNF
grammar).

### <a id="SECTION00031100000000000000"></a> Notation

- The format of each element is described by a rule like this:
  > *Stats*: &lt;stats *Name*> *Stat\** &lt;/stats>

  This indicates that a &lt;stats> element includes some attributes
  (specified by the *Name* rule) and contains zero or more
  individual statistics (specified by the *Stat* rule).
- Italicized names are defined by rules; they don't appear in the XML.
- An asterisk indicates zero or more occurrences of the preceding
  construct.
- Square brackets indicate an optional construct.
- A rules may have several alternatives, separated by vertical bars.
- Simple types like floats and strings are prefixed with "xs:",
  since they're defined by the XML Schema specification
  (<a id="tex2html8"></a><http://www.w3.org/TR/xmlschema-0/#CreatDt>).

### <a id="SECTION00031200000000000000"></a> Schema grammar

:   *Root*: &lt;rm:statsDoc> *Stats*\* &lt;/rm:statsDoc>

    *Stats*: &lt;stats *Name* *[StatsKind]*> *Stat*\* &lt;/stats>

    *Name*:

          name = xs:string *[*description = xs:string*]*

    *StatsKind*: kind = "frame"

             | kind = "section"

             | kind = "timers"

             | kind = "memstats"

             | kind = "shaders"

    *Stat*: *SimpleStat*

        | *TimerStat*

        | *RangeStat*

        | *MemoryStat*

        | *SetStat*

        | *HistogramStat*

    *SimpleStat*: &lt;int *Name*> xs:long &lt;/int>

              | &lt;float *Name*> xs:double &lt;/int>

              | &lt;string *Name*> xs:string &lt;/string>

    *TimerStat*:

        &lt;timer *Name*>

            &lt;elapsed> xs:double &lt;/elapsed>

          *[* &lt;user> xs:double &lt;/user>     *]*

          *[* &lt;system> xs:double &lt;/system> *]*

        &lt;/timer>

    *RangeStat*:

        &lt;range *Name*>

          &lt;current> xs:double &lt;/current>

          &lt;total> xs:double &lt;/total>

          &lt;min> xs:double &lt;/min>

          &lt;max> xs:double &lt;/max>

          &lt;average> xs:double &lt;/average>

          &lt;count> xs:double &lt;/count>

        &lt;/range>

    *MemoryStat*:

        &lt;memory *Name*>

          &lt;peak> xs:long &lt;/peak>

          &lt;current> xs:long &lt;/current>

        &lt;/memory>

    *SetStat*:   &lt;set *Name*> *SetMember*\* &lt;/set>

    *SetMember*: &lt;member> xs:string &lt;/member>

    *HistogramStat*: &lt;histogram *Name*> *HistogramBin*\* &lt;/histogram>

    *HistogramBin*:  &lt;bin label=xs:string> xs:long &lt;/bin>

---

# <a id="SECTION00040000000000000000"></a><a id="sec.XSLT"></a> 4 Formatting statistics with XSLT

It is straightforward to format a statistics XML file using a stylesheet
written in XSLT. Here are some references on XSLT:

- XSLT W3C Recommendation: <a id="tex2html9"></a><http://www.w3.org/TR/xslt>
- XSLT Tutorial: <a id="tex2html10"></a><http://www.w3schools.com/xsl>
- XSLT 2.0, 3rd Edition, Micahel Kay, Wiley Publishing, ISBN 0-7645-6909-0.
- XSLT Cookbook, Sal Mangano, O'Reilly Media, ISBN 0-596-00372-2.

An XSLT stylesheet consists of a sequence of *templates* that specify how
to transform XML to HTML or some other format. For example, here is a
template that specifies how to format a &lt;timer> statistic. (Some
additional boilerplate is required; see Appendix A for a
complete listing.)

```
  <xsl:template match="timer">
    <xsl:value-of select="elapsed"/> seconds
  </xsl:template>
```

The xsl:value-of construct is used to select the &lt;elapsed> member
of the &lt;timer> (any &lt;user> and &lt;system> tags are discarded).

Here is a recursive template that describes how a &lt;stats> list is
converted to an HTML list:

```
  <xsl:template match="stats">
    <ul>
      <xsl:for-each select="*">
	<li>
	  <xsl:value-of select="@description"/>:
	  <xsl:apply-templates select="."/>
	</li>
      </xsl:for-each>
    </ul>
  </xsl:template>
```

Note that the desired HTML output tags are intermingled with XSLT
instructions. This template matches any &lt;stats> tag and generates a
list enclosed in <ul> ... </ul>. The xsl:for-each construct
iterates over the items in the &lt;stats> list. Matching <li>
... </li> are generated for each item in the &lt;stats> list. Each item
in the HTML list contains the description attribute of a statistic,
followed by whatever HTML is generated by other templates for that kind of
statistic.

This example requires some refinement, since the description attribute
of a statistic is optional. In such cases the output should use the name attribute instead. We can encapsulate this behavior in an XSLT
function and replace

```
    <xsl:value-of select="@description"/>
```

with

```
    <xsl:call-template name="Description"/>
```

A function is declared like a template, but with a name attribute
instead of a match attribute:

```
  <xsl:template name="Description">
    <xsl:choose>
      <xsl:when test="@description != ''">
	<xsl:value-of select="@description"/>
      </xsl:when>
      <xsl:otherwise>
	<xsl:value-of select="@name"/>
      </xsl:otherwise>
    </xsl:choose>
  </xsl:template>
```

This function takes no arguments, but it has complete access to the current
XML node. Note that if/then/else is expressed rather clumsily in XSLT:

- The entire conditional is wrapped in &lt;xsl:choose>.
- Multiple branches can be specified using &lt;xsl:when test="...">.
- The final else branch (with no test) is enclosed by &lt;xsl:otherwise>.

Additional templates are necessary to handle structured statistics, like &lt;memory> and &lt;histogram> (see Appendix A for a complete listing).
Simple statistics like &lt;int> and float can be handled by a default
template that simply reports the value of the statistic (the description of
the statistic was reported by the &lt;stats> template above).

```
  <xsl:template match="*">
    <xsl:value-of select="."/>
  </xsl:template>
```

---

# <a id="SECTION00050000000000000000"></a><a id="sec.python"></a> 5 Processing statistics in Python

Python is well suited to handling XML. It's easy to load an XML
document using the minidom package:

```
    from xml.dom import minidom, Node
    docNode = minidom.parse("filename.xml").documentElement
```

This yields a Node object whose members include:

- attributes: A dictionary mapping attribute name to value.
- childNodes: A list of child nodes.
- nodeType: Usually Node.ELEMENT\_NODE or Node.TEXT\_NODE.
- data: A string containing the node text if nodeType is
  Node.TEXT\_NODE.

For example, here is a convenience function (a generator) for accessing the
children of a node, ignoring text nodes:

```
    def getChildren(node):
        "Return the child elements of the given XML node"
        return filter(lambda child: child.nodeType == Node.ELEMENT_NODE,
                      node.childNodes)
```

Getting the text of a node is also a common operation. Here's a fairly
general way to do it that handles nodes with multiple child text nodes:

```
    def getText(node):
        """ Returns the stripped text of the given node. Multiple text nodes
            are striped and joined by spaced. """
        return " ".join( [child.data.strip() for child in node.childNodes
                          if child.nodeType == Node.TEXT_NODE] )
```

Given those functions, here's a simple way to print a statistics XML file in
Python:

```
    from xml.dom import minidom, Node
    import sys

    def printf(format, *args):
        sys.stdout.write(format % args)

    def printStats(filename):
        root = minidom.parse(filename).documentElement
        for child in getChildren(root):
            printStat(child)

    def printStatsList(node, depth=0):
        printf("%s%s:\n", depth * "  ", node.attributes["name"].value)
        for child in getChildren(node):
            printStat(child, depth+1)

    def printStat(node, depth=0):
        if node.nodeName == "stats":
            printStatsList(node, depth+1)
        else:
            printf("%s%s: ", depth * "  ", node.attributes["name"].value)
            if node.nodeName in ["int", "float", "string"]:
                printf("%s\n", getText(node))
            else:
                printf("\n");
                for child in getChildren(node):
                    printf("%s%s: %s\n", (depth+1) * "  ",
                           child.nodeName, getText(child))
```

A more refined approach is to convert the XML into a tree of statistics and
then write methods that traverse the tree. Each node in the tree will be an
object that holds the components of a statistic in its members. Each kind of
statistic has a name and optional description, so it's natural for them to
inherit from a common base class:

```
    class Stat(object):
        name = ""
        description = ""

    class IntStat(Stat):
        value = 0

    class FloatStat(Stat):
        value = 0.0

    class TimerStat(Stat):
        elapsed = 0.0
        user = None          # optional
        system = None        # optional
```

(This is a partial listing; see Appendix B for a complete listing.)

Each of these classes can define an initialization method that constructs the
object from an XML node:

```
    class Stat(object):
        def __init__(self, node):
            self.name = node.getAttribute("name")
            self.description = node.getAttribute("description")

    class IntStat(Stat):
        def __init__(self, node):
            Stat.__init__(self, node)
            self.value = int(getText(node))

    class FloatStat(Stat):
        def __init__(self, node):
            Stat.__init__(self, node)
            self.value = float(getText(node))

    class TimerStat(Stat):
        def __init__(self, node):
            Stat.__init__(self, node)
            vals = [float(getText(child)) for child in getChildren(node)]
            self.elapsed = vals[0]
            if len(vals) > 1:
                self.user = vals[1]
                self.system = vals[2]
```

A &lt;stats> list also derives from the Stat base class, but
it also derives from the built-in list class. It looks up
the nodeName of each child in a dictionary to determine
which type of object to construct for that child:

```
    class StatsList(list, Stat):
        def __init__(self, node):
            Stat.__init__(self, node)
            nodeTypes = { "int" : IntStat,
                          "float" : FloatStat,
                          "timer" : TimerStat,
                          "stats" : StatsList
                          # ... and more...
                        }
            for child in getChildren(node):
                self.append( nodeTypes[child.nodeName](child) )
```

Finally, a &lt;statsDoc> can be handled just like a &lt;stats> list,
since it contains an arbitrary list of statistics. For convenience, let's
have the initialization function take a filename and call the minidom
XML parser:

```
    class StatsDoc(StatsList):
        def __init__(self, filename):
            docNode = minidom.parse(filename).documentElement
            StatsList.__init__(self, docNode)
```

Representing statistics as a tree of objects rather than an XML tree
has numerous advantages. Tree traversals can be implemented by
recursive methods. For example, each class can define a write
method that outputs the object as XML:

```
    import sys
    def printf(format, *args):
        sys.stdout.write(format % args)

    class IntStat(Stat):
        def write(self):
            printf('<int name="%s">%i</int>', self.name, self.value)

    class StatsList(list, Stat):
        def write(self):
            printf('<stats name="%s">\n', self.name)
            for child in self:
                child.write()
                printf("\n")
            printf("</stats>")
```

It's also much easier to perform transformations on trees of statistics
instead of XML trees. For example, summing the per-frame statistics
of a render is relatively straightforward.

---

# <a id="SECTION00060000000000000000"></a> 6 Processing statistics in C

C programmers have many XML libraries from which to chose. libxml2 is a good
choice (<a id="tex2html11"></a><http://xmlsoft.org>) because it's portable,
includes XPATH, and integrates well with libxslt
(<a id="tex2html12"></a><http://xmlsoft.org/XSLT>).

Here is some sample code that shows how to convert a statistics XML file to
plain text. (See Appendix C for a complete listing.)
The XML file is parsed as follows, yielding a &lt;statsDoc> node.

:   ```
    int main(int argc, char** argv) {
        /* NOTE: error checking omited for brevity. */
        doc = xmlParseFile(argv[1]);
        xmlNodePtr root = xmlDocGetRootElement(doc);

        printStatsDoc(root);  /* defined below */

        xmlFreeDoc(doc);
        xmlCleanupParser();
        return 0;
    }
    ```

The contents of a &lt;statsDoc> is a sequence of
&lt;stats> element, which can be processed as follows:

:   ```
    void printStatsDoc(xmlNodePtr node) {
        for (node = node->children; node != NULL; node = node->next)
            /* Ignore text nodes, which contain only whitespace. */
            if (node->type == XML_ELEMENT_NODE)
                printStatsList(node, 0);
    }
    ```

A &lt;stats> list has a name attribute, which is
extracted via xmlGetProp() (which returns a string that must be freed
via xmlFree()). After printing the name of the
&lt;stats> list, we print the children with nested indentation:

:   ```
    void printStatsList(xmlNodePtr node, int depth) {
        xmlChar* name = xmlGetProp(node, "name");
        indent(depth); printf("%s:\n", name);
        xmlFree(name);
        for (node = node->children; node != NULL; node = node->next)
            /* Ignore text nodes, which contain only whitespace. */
            if (node->type == XML_ELEMENT_NODE)
                printStat(node, depth+1);
    }
    ```

A &lt;stats> list contains individual stats, along with
nested &lt;stats> lists. We use the element name
(e.g. &lt;int>, &lt;float>, etc.) to
decide how to proceed:

:   ```
    void printStat(xmlNodePtr node, int depth) {
        /* Recursively print any nested stats lists. */
        if (!xmlStrcmp(node->name, "stats")) {
            printStatsList(node, depth+1);
            return;
        }
        /* Print the name of the stat. */
        xmlChar* name = xmlGetProp(node, "name");
        indent(depth); printf("%s: ", name);
        xmlFree(name);

        if (!xmlStrcmp(node->name, "int") ||
            !xmlStrcmp(node->name, "float") ||
            !xmlStrcmp(node->name, "string")) {
            printContent(node);
            printf("\n");
        }
        else
            printStructuredStat(node);
    }
    ```

Simple statistics contain text that is fetched with
xmlNodeListGetString() (note that it requires a pointer to the top of
the XML document, which we hold in a global variable).

:   ```
    void printContent(xmlNodePtr node) {
        xmlChar* text = xmlNodeListGetString(doc, node->children, 1);
        printf("%s", text);
        xmlFree(text);
    }
    ```

Structured statistics like &lt;timer> have a nested element
for each member. These can be handled generically as follows:

:   ```
    /* Print a structured stat that has simple members. */
    void printStructuredStat(xmlNodePtr node) {
        int first = 1;
        for (node = node->children; node != NULL; node = node->next) {
            /* Ignore text nodes, which contain only whitespace. */
            if (node->type == XML_ELEMENT_NODE) {
                if (!first) printf(", ");
                else first = 0;
                /* Print the member name and text. */
                printf("%s: ", node->name);
                printContent(node);
            }
        }
        printf("\n");
    }
    ```

Alternatively, since the format of structured statistics is described in the
XML Schema, it's safe to access the children by position.

:   ```
    void printMemoryStat(xmlNodePtr node, int depth) {
        /* Skip child text nodes, which contain only whitespace. */
        xmlNodePtr peak      = nth(node->children,  0);
        xmlNodePtr current   = nth(node->children, 1);

        printf("peak: ");     printContent(peak);
        printf("current: ");  printContent(current);
        printf("\n");
    }

    /* Get the nth element in a sequence of nodes, ignoring any text nodes. */
    xmlNodePtr nth(xmlNodePtr node, int n) {
        while (node) {
            if (node->type != XML_ELEMENT_NODE)
                node = node->next;
            else if (n == 0)
                return node;
            else {
                --n;
                node = node->next;
            }
        }
        return NULL;
    }
    ```

---

# <a id="SECTION00070000000000000000"></a><a id="appendix.XSLT"></a> Appendix A: Formatting statistics with XSLT

```
<?xml version="1.0" encoding="ISO-8859-1"?>

<xsl:stylesheet version="1.0"
xmlns:rm="http://renderman.pixar.com"
xmlns:xsl="http://www.w3.org/1999/XSL/Transform">

  <xsl:output method="html"/>

  <xsl:template match="/rm:statsDoc">
    <html>
      <body>
	<xsl:apply-templates select="*"/>
      </body>
    </html>
  </xsl:template>

  <xsl:template match="stats">
    <ul>
      <xsl:for-each select="*">
	<li>
	  <xsl:call-template name="Description"/>:
	  <xsl:apply-templates select="."/>
	</li>
      </xsl:for-each>
    </ul>
  </xsl:template>

  <xsl:template match="timer">
    <xsl:value-of select="format-number(elapsed, '0.0')"/> s
  </xsl:template>

  <xsl:template match="memory">
    <xsl:variable name="megs" select="peak div (1024*1024)"/>
    <xsl:value-of select="format-number($megs, '0.00')"/> M
  </xsl:template>

  <xsl:template match="range">
    current <xsl:value-of select="current"/>,
    total <xsl:value-of select="total"/>,
    max <xsl:value-of select="max"/>
  </xsl:template>

  <xsl:template match="histogram">
    <table border="1" cellpadding="2" cellspacing="0">
      <tr>
	<xsl:for-each select="*">
	  <td align="center" width="25">
	    <xsl:value-of select="@label"/>
	  </td>
	</xsl:for-each>
      </tr>
      <tr>
	<xsl:for-each select="*">
	  <td align="right">
	    <xsl:value-of select="."/>
	  </td>
	</xsl:for-each>
      </tr>
    </table>
  </xsl:template>

  <xsl:template match="set">
    <xsl:for-each select="*">
      <br/>
      <xsl:value-of select="."/>
    </xsl:for-each>
  </xsl:template>

  <xsl:template match="*">
    <xsl:value-of select="."/>
  </xsl:template>

  <xsl:template name="Description">
    <xsl:choose>
      <xsl:when test="@description != ''">
	<xsl:value-of select="@description"/>
      </xsl:when>
      <xsl:otherwise>
	<xsl:value-of select="@name"/>
      </xsl:otherwise>
    </xsl:choose>
  </xsl:template>

</xsl:stylesheet>
```

---

# <a id="SECTION00080000000000000000"></a><a id="appendix.python"></a> Appendix B: Parsing statistics in Python

```
import sys
from xml.dom import minidom, Node

def getChildren(node):
    "Return the child elements of the given XML node"
    return filter(lambda child: child.nodeType == Node.ELEMENT_NODE,
                  node.childNodes)

def getText(node):
    """ Returns the stripped text of the given node. Multiple text nodes
        are striped and joined by spaced. """
    return " ".join( [child.data.strip() for child in node.childNodes
                      if child.nodeType == Node.TEXT_NODE] )

class Stat(object):
    name = ""
    description = ""
    def __init__(self, node=None):
        if node:
            self.kind = node.nodeName
            self.name = node.getAttribute("name")
            self.description = node.getAttribute("description")
    def __repr__(self): return self.name

class IntStat(Stat):
    value = 0
    def __init__(self, node):
        Stat.__init__(self, node)
        if node:
            self.value = int(getText(node))

class FloatStat(Stat):
    value = 0.0
    def __init__(self, node):
        Stat.__init__(self, node)
        if node:
            self.value = float(getText(node))

class StringStat(Stat):
    value = ""
    def __init__(self, node):
        Stat.__init__(self, node)
        if node:
            self.value = getText(node)

class TimerStat(Stat):
    elapsed = 0.0
    user = 0.0
    system = 0.0

    def __init__(self, node):
        Stat.__init__(self, node)
        if node:
            vals = [float(getText(child)) for child in getChildren(node)]
            self.elapsed = vals[0]
            if len(vals) > 1:
                self.user = vals[1]
                self.system = vals[2]

class RangeStat(Stat):
    current = 0.0
    total   = 0.0
    min     = 0.0
    max     = 0.0
    average = 0.0
    count   = 0.0

    def __init__(self, node):
        Stat.__init__(self, node)
        if node:
            (self.current, self.total, self.min, self.max,
             self.average, self.count) = \
             [float(getText(child)) for child in getChildren(node)]

class MemoryStat(Stat):
    peak = 0
    current = 0

    def __init__(self, node):
        Stat.__init__(self, node)
        if node:
            (self.peak, self.current) = \
                   [int(getText(child)) for child in getChildren(node)]

class SetStat(list, Stat):
    def __init__(self, node):
        Stat.__init__(self, node)
        if node:
            for child in getChildren(node):
                self.append(getText(child))

class HistogramStat(Stat):
    labels = []
    bins = []

    def __init__(self, node):
        Stat.__init__(self, node)
        if node:
            for bin in getChildren(node):
                self.labels.append(bin.getAttribute("label"))
                self.bins.append(int(getText(bin)))

class StatsList(list, Stat):
    def __init__(self, node):
        Stat.__init__(self, node)
        if node:
            nodeTypes = { "int" : IntStat,
                          "float" : FloatStat,
                          "string" : StringStat,
                          "timer" : TimerStat,
                          "range" : RangeStat,
                          "memory" : MemoryStat,
                          "set" : SetStat,
                          "histogram" : HistogramStat,
                          "stats" : StatsList }
            for child in getChildren(node):
                self.append( nodeTypes[child.nodeName](child) )

class StatsDoc(StatsList):
    def __init__(self, filename):
        docNode = minidom.parse(filename).documentElement
        StatsList.__init__(self, docNode)
```

---

# <a id="SECTION00090000000000000000"></a><a id="appendix.C"></a> Appendix C: Parsing statistics in C

```
#include <libxml/parser.h>
#include <libxml/tree.h>
#include <stdio.h>
#include <stdlib.h>
#include <assert.h>

static xmlDocPtr doc = NULL;

static void indent(int depth) {
    int i;
    for (i = 0; i < depth; ++i)
        printf("  ");
}

static void printContent(xmlNodePtr node) {
    xmlChar* text = xmlNodeListGetString(doc, node->children, 1);
    printf("%s", text);
    xmlFree(text);
}

/* Get the nth element in a sequence of nodes, ignoring any text nodes. */
static xmlNodePtr nth(xmlNodePtr node, int n) {
    while (node) {
        if (node->type != XML_ELEMENT_NODE)
            node = node->next;
        else if (n == 0)
            return node;
        else {
            --n;
            node = node->next;
        }
    }
    return NULL;
}

/* Print a structured stat that has simple members. */
static void printStructuredStat(xmlNodePtr node) {
    int first = 1;
    for (node = node->children; node != NULL; node = node->next) {
        /* Ignore text nodes, which contain only whitespace. */
        if (node->type == XML_ELEMENT_NODE) {
            if (!first) printf(", ");
            else first = 0;
            /* Print the member name and text. */
            printf("%s: ", node->name);
            printContent(node);
        }
    }
    printf("\n");
}

/* Forward declaration */
static void printStatsList(xmlNodePtr node, int depth);

static void printStat(xmlNodePtr node, int depth) {
    /* Recursively print any nested stats lists. */
    if (!xmlStrcmp(node->name, "stats")) {
        printStatsList(node, depth+1);
        return;
    }
    /* Print the name of the stat. */
    xmlChar* name = xmlGetProp(node, "name");
    indent(depth); printf("%s: ", name);
    xmlFree(name);

    if (!xmlStrcmp(node->name, "int") ||
        !xmlStrcmp(node->name, "float") ||
        !xmlStrcmp(node->name, "string")) {
        printContent(node);
        printf("\n");
    }
    else
        printStructuredStat(node);
}

static void printStatsList(xmlNodePtr node, int depth) {
    xmlChar* name = xmlGetProp(node, "name");
    indent(depth); printf("%s:\n", name);
    xmlFree(name);
    for (node = node->children; node != NULL; node = node->next)
        /* Ignore text nodes, which contain only whitespace. */
        if (node->type == XML_ELEMENT_NODE)
            printStat(node, depth+1);
}

static void printStatsDoc(xmlNodePtr node) {
    for (node = node->children; node != NULL; node = node->next)
        /* Ignore text nodes, which contain only whitespace. */
        if (node->type == XML_ELEMENT_NODE)
            printStatsList(node, 0);
}

int main(int argc, char** argv) {
    /* NOTE: error checking omitted for brevity */
    doc = xmlParseFile(argv[1]);
    xmlNodePtr root = xmlDocGetRootElement(doc);
    printStatsDoc(root);
    xmlFreeDoc(doc);
    xmlCleanupParser();
    return 0;
}
```

---

{{< pixar-permission >}}
